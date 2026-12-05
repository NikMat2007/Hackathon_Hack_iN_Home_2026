#include "logic.h"

#include <algorithm>
#include <cctype>
#include <set>
#include <stdexcept>

#include <nlohmann/json.hpp>

using json = nlohmann::json;

std::vector<Order> orders;
std::map<std::string, int> inventory;

namespace {

bool split_id(const std::string& id, std::string& prefix, long long& num) {
    size_t i = id.size();
    while (i > 0 && std::isdigit(static_cast<unsigned char>(id[i - 1]))) --i;
    if (i == id.size() || id.size() - i > 18) return false;
    prefix = id.substr(0, i);
    num = std::stoll(id.substr(i));
    return true;
}

bool id_less(const std::string& a, const std::string& b) {
    std::string pa, pb;
    long long na, nb;
    if (split_id(a, pa, na) && split_id(b, pb, nb) && pa == pb && na != nb) return na < nb;
    return a < b;
}

bool order_less(const Order* x, const Order* y) {
    if (x->priority != y->priority) return x->priority < y->priority;
    return id_less(x->id, y->id);
}

int require_int(const json& v, const std::string& what) {
    if (!v.is_number_integer()) throw std::runtime_error(what + ": ожидается целое число");
    return v.get<int>();
}

void load_data_impl(const json& j) {
    if (!j.is_object()) throw std::runtime_error("Корень JSON должен быть объектом");

    std::map<std::string, int> new_inv;
    std::vector<Order> new_orders;

    if (!j.contains("stock") || !j["stock"].is_object())
        throw std::runtime_error("Отсутствует поле \"stock\" (объект)");
    for (auto it = j["stock"].begin(); it != j["stock"].end(); ++it) {
        int q = require_int(it.value(), "stock." + it.key());
        if (q < 0) throw std::runtime_error("Отрицательный остаток: " + it.key());
        new_inv[it.key()] = q;
    }

    if (!j.contains("requests") || !j["requests"].is_array())
        throw std::runtime_error("Отсутствует поле \"requests\" (массив)");
    std::set<std::string> seen;
    for (const auto& r : j["requests"]) {
        if (!r.is_object()) throw std::runtime_error("Заявка должна быть объектом");
        if (!r.contains("id") || !r["id"].is_string() || r["id"].get<std::string>().empty())
            throw std::runtime_error("У заявки нет корректного \"id\"");
        Order o;
        o.id = r["id"].get<std::string>();
        if (!seen.insert(o.id).second) throw std::runtime_error("Дублирующийся id заявки: " + o.id);

        if (!r.contains("priority")) throw std::runtime_error("Нет priority у заявки " + o.id);
        o.priority = require_int(r["priority"], "priority заявки " + o.id);
        if (o.priority < 1 || o.priority > 3)
            throw std::runtime_error("priority заявки " + o.id + " должен быть 1, 2 или 3");

        if (!r.contains("items") || !r["items"].is_object())
            throw std::runtime_error("Нет \"items\" (объект) у заявки " + o.id);
        for (auto it = r["items"].begin(); it != r["items"].end(); ++it) {
            int q = require_int(it.value(), "items." + it.key() + " заявки " + o.id);
            if (q <= 0) throw std::runtime_error("Количество должно быть > 0: " + it.key() + " в " + o.id);
            o.required_materials[it.key()] = q;
        }
        o.status = "waiting";
        new_orders.push_back(std::move(o));
    }

    inventory = std::move(new_inv);
    orders = std::move(new_orders);
    distribute();
}

}  

bool load_data(const json& data, std::string& error) {
    try {
        load_data_impl(data);
        return true;
    } catch (const std::exception& e) {
        error = e.what();
        return false;
    }
}

void distribute() {
    std::vector<Order*> waiting;
    for (auto& o : orders)
        if (o.status == "waiting") waiting.push_back(&o);
    std::stable_sort(waiting.begin(), waiting.end(), order_less);

    for (Order* o : waiting) {
        o->deficit.clear();
        for (const auto& [mat, need] : o->required_materials) {
            auto it = inventory.find(mat);
            int have = (it == inventory.end()) ? 0 : it->second;
            if (have < need) o->deficit.push_back({mat, need - have});
        }
        if (o->deficit.empty()) {
            for (const auto& [mat, need] : o->required_materials) inventory[mat] -= need;
            o->status = "reserved";
        }
    }
}

bool cancel_order(const std::string& id, std::string& error) {
    auto it = std::find_if(orders.begin(), orders.end(), [&](const Order& o) { return o.id == id; });
    if (it == orders.end()) {
        error = "Заявка не найдена: " + id;
        return false;
    }
    if (it->status != "reserved") {
        error = "Отменить можно только заявку со статусом reserved: " + id;
        return false;
    }
    for (const auto& [mat, qty] : it->required_materials) inventory[mat] += qty;
    it->status = "cancelled";
    it->deficit.clear();
    distribute();
    return true;
}

json serialize_state() {
    std::vector<const Order*> sorted;
    for (const auto& o : orders) sorted.push_back(&o);
    std::stable_sort(sorted.begin(), sorted.end(),
                     [](const Order* a, const Order* b) { return id_less(a->id, b->id); });

    json out;
    out["requests"] = json::array();
    for (const Order* o : sorted) {
        json jo;
        jo["id"] = o->id;
        jo["status"] = o->status;
        json s = json::object();
        for (const auto& di : o->deficit) s[di.material] = di.missing;
        jo["shortages"] = s;
        out["requests"].push_back(jo);
    }
    out["free_stock"] = inventory;
    return out;
}