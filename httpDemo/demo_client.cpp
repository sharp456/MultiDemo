//
// Created by work on 25-8-18.
//
// demo_client.cpp
#include "httplib.h"
#include <iostream>

using namespace httplib;

void print(const Result& res) {
    if (res) {
        std::cout << "Status: " << res->status << "\n";
        std::cout << "Body  : " << res->body << "\n\n";
    } else {
        std::cout << "Error : " << to_string(res.error()) << "\n\n";
    }
}

int main() {
    Client cli("localhost", 8080);

    // GET 200
    print(cli.Get("/api/hello"));

    // POST 201
    print(cli.Post("/api/users", "{}", "application/json"));

    // DELETE 204
    print(cli.Delete("/api/users/42"));

    // GET 400
    print(cli.Get("/api/search"));               // 缺少 q
    print(cli.Get("/api/search?q=c++"));         // 正常

    // GET 401
    print(cli.Get("/api/me"));                   // 无 Authorization
    Headers h = {{"Authorization", "Bearer 123"}};
    print(cli.Get("/api/me", h));                // 带 token

    // GET 403
    print(cli.Get("/api/admin"));

    // PUT 409
    print(cli.Put("/api/users/42", "{}", "application/json"));

    // GET 500
    print(cli.Get("/api/throw"));

    // GET 503
    print(cli.Get("/api/health"));
}