#pragma once

#include <string>

class Contact
{
private:
    std::string name;
    std::string phone;

public:
    Contact(const std::string& name, const std::string& phone)
        : name(name), phone(phone)
    {}

    // возвращаем поля для чтения без копирования
    const std::string& getName() const
    {
        return name;
    }

    const std::string& getPhone() const
    {
        return phone;
    }
};