// ============================================================================
// REST-сервер: точка входа.
// ============================================================================

#include "src/lib/httplib.h"
#include "src/json.hpp"
#include "src/crypto.hpp"
#include "src/database.hpp"
#include "src/routes/auth.hpp"
#include "src/routes/public.hpp"
#include "src/modules/example/stats.hpp"
#include "src/modules/individual/task.hpp"


#include <iostream>
#include <fstream>
#include <sstream>
#include <exception>

int main() {
    // Фиксируем местное время один раз, до обработки запросов.
    const std::string server_started_at = now_iso();
    std::cout << "Время запуска сервера: " << server_started_at << std::endl;

    // ---- 1. Инициализация ----
    if (!load_sqlite_dll()) { std::cerr << "[FATAL] SQLite loader failed\n"; return 1; }
    if (!init_database())   { std::cerr << "[FATAL] Database init failed\n"; return 1; }

    sqlite3_exec(db, "DELETE FROM sessions;", nullptr, nullptr, nullptr);

    // ---- 2. Создаём сервер ----
    httplib::Server svr;

    // ---- 3. Ограничение размера тела запроса ----
    svr.set_payload_max_length(1024 * 1024);

    // ---- 4. Логирование запросов ----
    svr.set_logger([](const httplib::Request& req, const httplib::Response& res) {
        std::cout << "[" << req.method << "] " << req.path
                  << " -> " << res.status << std::endl;
        // Записываем каждый HTTP-запрос в системный журнал logs
        if (req.path != "/api/v1.1/admin/stats") {
            write_log("HTTP", req.method + " " + req.path + " -> " + std::to_string(res.status));
        }
    });

    // ---- 5. Единый формат ошибок ----
    svr.set_error_handler([](const httplib::Request& req, httplib::Response& res) {
        // Формируем стандартное тело только если обработчик роута не задал своё описание ошибки
        if (!res.body.empty()) return;
        JObj o;
        o.int_("status", res.status);
        o.str("error", "Request failed");
        o.str("path", req.path);
        res.set_content(o.str(), "application/json");
    });

    // ---- 6. Перехват исключений ----
    svr.set_exception_handler(
        [](const httplib::Request&, httplib::Response& res, std::exception_ptr ep) {
            std::string msg = "unknown";
            try { std::rethrow_exception(ep); }
            catch (const std::exception& e) { msg = e.what(); }
            catch (...) {}
            JObj o;
            o.str("error", "Internal error");
            o.str("detail", msg);
            res.status = 500;
            res.set_content(o.str(), "application/json");
        });

    // ---- 7. CORS ----
    svr.set_pre_routing_handler([](const httplib::Request&, httplib::Response& res) {
        res.set_header("Access-Control-Allow-Origin", "http://127.0.0.1:8081");
        res.set_header("Access-Control-Allow-Methods", "GET,POST,PUT,DELETE,OPTIONS");
        res.set_header("Access-Control-Allow-Headers", "Authorization,Content-Type");
        return httplib::Server::HandlerResponse::Unhandled;
    });

   svr.Options(R"(.*)", [](const httplib::Request&, httplib::Response& res) {
        res.status = 204;
    });    

    // ---- 8. Healthcheck и раздача веб-интерфейса ----
    svr.Get("/", [](const httplib::Request&, httplib::Response& res) {
        std::ifstream f("frontend/index.html", std::ios::binary);
        if (!f) { res.status = 404; return; }
        std::ostringstream ss; ss << f.rdbuf();
        res.set_content(ss.str(), "text/html; charset=utf-8");
    });

    svr.Get("/health", [server_started_at](const httplib::Request&, httplib::Response& res) {
        JObj o;
        o.str("status", "ok");
        o.str("server_started_at", server_started_at);
        res.set_content(o.str(), "application/json");
    });

    // ---- 9. Роуты ----
    Auth::init_routes(svr);
    Public::init_routes(svr);
    Example::init_routes(svr);      
    Individual::init_routes(svr, server_started_at);    

    // ---- 10. Старт ----
    std::cout << "=============================================" << std::endl;
    std::cout << "  Server running on http://127.0.0.1:8081"    << std::endl;
    std::cout << "  Healthcheck: http://127.0.0.1:8081/health"  << std::endl;
    std::cout << "=============================================" << std::endl;

    if (!svr.listen("127.0.0.1", 8081)) {
        std::cerr << "Не удалось открыть порт 8081." << std::endl;
        sqlite3_close(db);
        return 1;
    }

    sqlite3_close(db);
    return 0;
}