#pragma once

#include "Contact.hpp"

#include <cstddef>
#include <filesystem>
#include <string>
#include <vector>

class ContactBook
{
private:
    std::vector<Contact> contacts;
    std::filesystem::path filename;

    bool saveContacts(const std::vector<Contact>& updated) const;

public:
    explicit ContactBook(std::filesystem::path filename = "contacts.txt");

    static bool isValidField(const std::string& text);

    // возвращаем номер по маске или пустую строку при ошибке
    static std::string formatPhone(const std::string& phone);

    bool loadContacts();
    bool addContact(const std::string& name, const std::string& phone);
    bool editContact(std::size_t index, const std::string& name,
        const std::string& phone);
    bool removeContact(std::size_t index);

    const std::vector<Contact>& getContacts() const;
    std::vector<Contact> findContacts(const std::string& query) const;
};