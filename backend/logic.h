#pragma once
#include <map>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

struct DeficitItem {
    std::string material;
    int missing;
};

struct Order {
    std::string id;
    int priority = 3;
    std::string status = "waiting";
    std::map<std::string, int> required_materials;
    std::vector<DeficitItem> deficit;
};

extern std::vector<Order> orders;
extern std::map<std::string, int> inventory;

bool load_data(const nlohmann::json& data, std::string& error);

void distribute();

bool cancel_order(const std::string& id, std::string& error);

nlohmann::json serialize_state();