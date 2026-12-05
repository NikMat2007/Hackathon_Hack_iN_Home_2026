#include "logic.h"
#include <httplib.h>
#include <iostream>
#include <mutex>
#include <string>

namespace {

    std::mutex g_state_mutex;

    void apply_cors(httplib::Response& res) {
        res.set_header("Access-Control-Allow-Origin", "*");
        res.set_header("Access-Control-Allow-Methods", "GET, POST, OPTIONS");
        res.set_header("Access-Control-Allow-Headers", "Content-Type");
    }

    void send_json(httplib::Response& res,
        int status_code,
        const nlohmann::json& payload,
        bool as_attachment = false) {
        apply_cors(res);
        res.status = status_code;
        if (as_attachment) {
            res.set_header("Content-Disposition", "attachment; filename=\"result.json\"");
        }
        res.set_content(
            payload.dump(2, ' ', false, nlohmann::json::error_handler_t::replace),
            "application/json; charset=utf-8");
    }

    void send_error(httplib::Response& res, int status_code, const std::string& reason) {
        send_json(res, status_code, nlohmann::json{ {"error", reason} });
    }

    bool parse_json_body(const std::string& body, nlohmann::json& out, std::string& error_reason) {
        if (body.empty()) {
            error_reason = "Тело запроса пустое";
            return false;
        }
        try {
            out = nlohmann::json::parse(body);
            return true;
        }
        catch (const nlohmann::json::parse_error& e) {
            error_reason = std::string("Некорректный JSON: ") + e.what();
            return false;
        }
    }

} // namespace

int main() {
    httplib::Server svr;

    svr.set_mount_point("/", "./web");

    svr.set_exception_handler([](const httplib::Request&, httplib::Response& res, std::exception_ptr) {
        res.status = 400;
        res.set_header("Access-Control-Allow-Origin", "*");
        res.set_content("{\"error\":\"Не удалось обработать запрос\"}", "application/json; charset=utf-8");
        });

    svr.Options(R"(.*)", [](const httplib::Request&, httplib::Response& res) {
        apply_cors(res);
        res.status = 204;
        });

    svr.Post("/api/upload", [](const httplib::Request& req, httplib::Response& res) {
        nlohmann::json parsed;
        std::string parse_err;
        if (!parse_json_body(req.body, parsed, parse_err)) {
            send_error(res, 400, parse_err);
            return;
        }

        std::lock_guard<std::mutex> lock(g_state_mutex);

        auto prev_orders = orders;
        auto prev_inventory = inventory;
        std::string logic_err;

        try {
            if (!load_data(parsed, logic_err)) {
                orders = std::move(prev_orders);
                inventory = std::move(prev_inventory);
                send_error(res, 400, logic_err.empty() ? "Ошибка валидации входных данных" : logic_err);
                return;
            }

            distribute();
            send_json(res, 200, serialize_state());
        }
        catch (const std::exception& e) {
            orders = std::move(prev_orders);
            inventory = std::move(prev_inventory);
            send_error(res, 400, std::string("Ошибка обработки данных: ") + e.what());
        }
        });

    svr.Post("/api/cancel", [](const httplib::Request& req, httplib::Response& res) {
        nlohmann::json parsed;
        std::string parse_err;
        if (!parse_json_body(req.body, parsed, parse_err)) {
            send_error(res, 400, parse_err);
            return;
        }

        if (!parsed.is_object() || !parsed.contains("order_id") || !parsed["order_id"].is_string()) {
            send_error(res, 400, "Ожидается объект с полем 'order_id' (строка)");
            return;
        }

        const std::string order_id = parsed["order_id"].get<std::string>();
        if (order_id.empty()) {
            send_error(res, 400, "Поле 'order_id' не должно быть пустым");
            return;
        }

        std::lock_guard<std::mutex> lock(g_state_mutex);

        auto prev_orders = orders;
        auto prev_inventory = inventory;
        std::string logic_err;

        try {
            if (!cancel_order(order_id, logic_err)) {
                orders = std::move(prev_orders);
                inventory = std::move(prev_inventory);
                send_error(res, 400, logic_err.empty() ? "Не удалось отменить заявку" : logic_err);
                return;
            }

            send_json(res, 200, serialize_state());
        }
        catch (const std::exception& e) {
            orders = std::move(prev_orders);
            inventory = std::move(prev_inventory);
            send_error(res, 400, std::string("Ошибка при отмене заявки: ") + e.what());
        }
        });

    svr.Get("/api/export", [](const httplib::Request&, httplib::Response& res) {
        std::lock_guard<std::mutex> lock(g_state_mutex);
        send_json(res, 200, serialize_state(), /*as_attachment=*/true);
        });

    const std::string host = "0.0.0.0";
    const int port = 8080;
    std::cout << "HTTP server listening on http://localhost:" << port << std::endl;

    if (!svr.listen(host, port)) {
        std::cerr << "Failed to start server on " << host << ":" << port << std::endl;
        return 1;
    }

    return 0;
}