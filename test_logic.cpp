#include <cassert>
#include <fstream>
#include <iostream>
#include <sstream>
#include <nlohmann/json.hpp>
#include "logic.h"

static const Order& get(const std::string& id) {
    for (auto& o : orders) if (o.id == id) return o;
    throw std::runtime_error("no " + id);
}
static int inv(const std::string& m) { return inventory.count(m) ? inventory[m] : 0; }

int main(int argc, char** argv) {
    std::ifstream f(argc > 1 ? argv[1] : "demo.json");
    std::stringstream ss; ss << f.rdbuf();

    load_data(ss.str());
    assert(get("R101").status == "reserved");
    assert(get("R103").status == "reserved");
    assert(get("R104").status == "reserved");
    assert(get("R102").status == "waiting");
    assert(get("R102").deficit.size() == 2);
    for (auto& d : get("R102").deficit) assert(d.missing == 2); 
    std::cout << "После загрузки:\n" << serialize_state() << "\n";

    cancel_order("R101");
    assert(get("R101").status == "cancelled");
    assert(get("R103").status == "reserved");
    assert(get("R104").status == "reserved");
    assert(get("R102").status == "reserved");
    assert(inv("ONT") == 1 && inv("CORD") == 0 && inv("ADAPTER") == 0);
    std::cout << "После отмены R101:\n" << serialize_state() << "\n";
    auto before = serialize_state();
    try { load_data("{ broken"); assert(false); } catch (const std::runtime_error& e) { std::cout << "OK ошибка: " << e.what() << "\n"; }
    try { load_data(R"({"stock":{"A":-1},"requests":[]})"); assert(false); } catch (const std::runtime_error&) {}
    assert(serialize_state() == before);
    auto cmp = [](const std::string& state, const char* path) {
        std::ifstream e(path);
        if (!e) { std::cout << "(нет " << path << ", пропуск)\n"; return; }
        auto exp = nlohmann::json::parse(e);
        assert(nlohmann::json::parse(state) == exp);
        std::cout << "Совпало с " << path << "\n";
    };
    load_data(ss.str());
    cmp(serialize_state(), "expected_before_cancel.json");
    cancel_order("R101");
    cmp(serialize_state(), "expected_after_cancel_R101.json");

    std::cout << "ВСЕ ТЕСТЫ ПРОЙДЕНЫ\n";
}


// Сборка: g++ -std=c++17 test_logic.cpp logic.cpp -o test_logic  
// Запуск: ./test_logic demo.json