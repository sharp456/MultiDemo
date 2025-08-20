// demo_server.cpp
#include "httplib.h"
#include <iostream>

using namespace httplib;

int main() {
    Server svr;

    // 200 OK —— 成功返回
    svr.Get("/api/hello", [](const Request&, Response& res) {
        res.set_content("Hello, world!", "text/plain");
    });

    // 201 Created —— 资源创建成功
    svr.Post("/api/users", [](const Request& req, Response& res) {
        res.status = 201;
        res.set_content(R"({"id":42})", "application/json");
    });

    // 204 No Content —— 删除成功无返回体
    svr.Delete("/api/users/(\\d+)", [](const Request& req, Response& res) {
        res.status = 204;
    });

    // 400 Bad Request —— 参数缺失
    svr.Get("/api/search", [](const Request& req, Response& res) {
        if (!req.has_param("q")) {
            res.status = 400;
            res.set_content("Missing query param 'q'", "text/plain");
            return;
        }
        res.set_content("results for " + req.get_param_value("q"), "text/plain");
    });

    // 401 Unauthorized —— 需要登录
    svr.Get("/api/me", [](const Request& req, Response& res) {
        if (!req.has_header("Authorization")) {
            res.status = 401;
            res.set_header("WWW-Authenticate", "Bearer");
            res.set_content("Please login", "text/plain");
            return;
        }
        res.set_content("Welcome back", "text/plain");
    });

    // 403 Forbidden —— 权限不足
    svr.Get("/api/admin", [](const Request& req, Response& res) {
        res.status = 403;
        res.set_content("Admin only", "text/plain");
    });

    // 404 Not Found —— 路由不存在
    svr.set_error_handler([](const Request&, Response& res) {
        if (res.status == 404) {
            res.set_content("Custom 404: resource not found", "text/plain");
        }
    });

    // 409 Conflict —— 资源已存在
    svr.Put("/api/users/(\\d+)", [](const Request& req, Response& res) {
        res.status = 409;
        res.set_content("User already exists", "text/plain");
    });

    // 500 Internal Server Error —— 故意抛错
    svr.Get("/api/throw", [](const Request&, Response&) {
        throw std::runtime_error("something went wrong");
    });

    // 503 Service Unavailable —— 维护中
    svr.Get("/api/health", [](const Request&, Response& res) {
        res.status = 503;
        res.set_content("Under maintenance", "text/plain");
    });

    // 统一异常处理
    svr.set_exception_handler([](const Request&, Response& res, std::exception_ptr ep) {
        res.status = 500;
        try {
            std::rethrow_exception(ep);
        } catch (const std::exception& e) {
            res.set_content(std::string("Internal error: ") + e.what(), "text/plain");
        } catch (...) {
            res.set_content("Unknown internal error", "text/plain");
        }
    });

    std::cout << "Server running at http://localhost:8080\n";
    svr.listen("0.0.0.0", 8080);
}