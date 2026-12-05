#include <cassert>
#include <fstream>
#include <iostream>
#include <sstream>
#include <nlohmann/json.hpp>
#include "logic.h"

using json = nlohmann::json;

static const Order& get(const std::string& id) {
    for (auto& o : orders) if (o.id == id) return o;
    throw std::runtime_error("no " + id);
}

static int inv(const std::string& m) {
    return inventory.count(m) ? inventory[m] : 0;
}

static void cmp(const json& state, const char* path) {
    std::ifstream e(path);
    if (!e) { std::cout << "(нет " << path << ", пропуск)\n"; return; }
    assert(state == json::parse(e));
    std::cout << "Совпало с " << path << "\n";
}

int main(int argc, char** argv) {
    std::ifstream f(argc > 1 ? argv[1] : "demo.json");
    json input = json::parse(f);
    std::string err;

    assert(load_data(input, err));
    assert(get("R101").status == "reserved");
    assert(get("R103").status == "reserved");
    assert(get("R104").status == "reserved");
    assert(get("R102").status == "waiting");
    assert(get("R102").deficit.size() == 2);
    for (auto& d : get("R102").deficit) assert(d.missing == 2);
    std::cout << "После загрузки:\n" << serialize_state().dump(2) << "\n";
    cmp(serialize_state(), "expected_before_cancel.json");

    assert(cancel_order("R101", err));
    assert(get("R101").status == "cancelled");
    assert(get("R103").status == "reserved");
    assert(get("R104").status == "reserved");
    assert(get("R102").status == "reserved");
    assert(inv("ONT") == 1 && inv("CORD") == 0 && inv("ADAPTER") == 0);
    std::cout << "После отмены R101:\n" << serialize_state().dump(2) << "\n";
    cmp(serialize_state(), "expected_after_cancel_R101.json");

    assert(!cancel_order("R101", err));
    assert(!cancel_order("NOPE", err));

    json before = serialize_state();
    assert(!load_data(json::parse(R"({"stock":{"A":-1},"requests":[]})"), err));
    std::cout << "OK ошибка: " << err << "\n";
    assert(!load_data(json::parse(R"({"stock":{},"requests":[{"id":"X","priority":9,"items":{}}]})"), err));
    assert(!load_data(json::parse(R"([1,2,3])"), err));
    assert(serialize_state() == before);

    std::cout << "ВСЕ ТЕСТЫ ПРОЙДЕНЫ\n";
}