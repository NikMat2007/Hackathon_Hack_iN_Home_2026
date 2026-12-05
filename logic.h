#pragma once
#include <map>
#include <string>
#include <vector>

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
 
void load_data(const std::string& json_text);

void distribute();

void cancel_order(const std::string& id);

std::string serialize_state();