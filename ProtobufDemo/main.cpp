//
// Created by work on 25-8-18.
//
#include "addressbook.pb.h"
#include <iostream>

int main() {
    tutorial::Person person;
    person.set_id(42);
    person.set_name("Alice");
    person.set_email("alice@example.com");

    // 序列化
    std::string bytes;
    if (!person.SerializeToString(&bytes)) {
        std::cerr << "serialize failed\n";
        return 1;
    }

    // 反序列化
    tutorial::Person clone;
    if (!clone.ParseFromString(bytes)) {
        std::cerr << "parse failed\n";
        return 1;
    }

    std::cout << "id   : " << clone.id() << '\n'
              << "name : " << clone.name() << '\n'
              << "email: " << clone.email() << '\n';
    return 0;
}