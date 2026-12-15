#include "ContactBook.hpp"

#include <charconv>
#include <iostream>
#include <string>

#ifdef _WIN32
#include <windows.h>
#endif

namespace
{
    void printSeparator()
    {
        std::cout << "----------------------------------------\n";
    }

    void showContacts(const std::vector<Contact>& contacts)
    {
        if (contacts.empty())
        {
            std::cout << "Список контактов пуст.\n";
            return;
        }

        for (std::size_t i = 0; i < contacts.size(); ++i)
        {
            const Contact& contact = contacts[i];
            std::cout << i + 1 << ". " << contact.getName()
                << " — " << contact.getPhone() << '\n';
        }
    }

    bool readContact(std::string& name, std::string& phone)
    {
        std::cout << "Имя: ";
        if (!std::getline(std::cin, name))
        {
            return false;
        }

        while (true)
        {
            std::cout << "Телефон, начиная с +7 или 8: ";
            if (!std::getline(std::cin, phone))
            {
                return false;
            }

            printSeparator();

            if (!ContactBook::formatPhone(phone).empty())
            {
                return true;
            }

            std::cout << "Номер должен начинаться с +7 или 8, "
                << "после которых идут 10 цифр.\n";
            printSeparator();
        }
    }

    bool selectContact(const ContactBook& book, std::size_t& index)
    {
        const auto& contacts = book.getContacts();
        showContacts(contacts);

        if (contacts.empty())
        {
            return false;
        }

        printSeparator();
        std::cout << "Введите номер контакта: ";

        std::string input;
        if (!std::getline(std::cin, input))
        {
            return false;
        }

        printSeparator();

        std::size_t number = 0;
        const char* end = input.data() + input.size();
        const auto result = std::from_chars(input.data(), end, number);

        if (result.ec != std::errc{} || result.ptr != end ||
            number == 0 || number > contacts.size())
        {
            std::cout << "Неверный номер контакта.\n";
            return false;
        }

        index = number - 1;
        return true;
    }
}

int main()
{
#ifdef _WIN32
    SetConsoleCP(CP_UTF8);
    SetConsoleOutputCP(CP_UTF8);
#endif

    ContactBook book;

    if (!book.loadContacts())
    {
        std::cerr << "Не удалось прочитать contacts.txt. Проверьте файл.\n";
        printSeparator();
        return 1;
    }

    while (true)
    {
        printSeparator();

        std::cout << "1. Показать все контакты\n"
            << "2. Добавить контакт\n"
            << "3. Изменить контакт\n"
            << "4. Удалить контакт\n"
            << "5. Найти контакты\n"
            << "0. Выйти\n"
            << "Выберите команду: ";

        std::string command;
        if (!std::getline(std::cin, command) || command == "0")
        {
            break;
        }

        printSeparator();

        if (command == "1")
        {
            showContacts(book.getContacts());
        }
        else if (command == "2" || command == "3")
        {
            std::size_t index = 0;
            if (command == "3" && !selectContact(book, index))
            {
                continue;
            }

            std::string name;
            std::string phone;
            if (!readContact(name, phone))
            {
                break;
            }

            if (!ContactBook::isValidField(name))
            {
                std::cout << "Введите непустое имя без табуляции.\n";
                continue;
            }

            bool saved;
            if (command == "2")
            {
                saved = book.addContact(name, phone);
            }
            else
            {
                saved = book.editContact(index, name, phone);
            }

            if (saved)
            {
                std::cout << "Контакт сохранён.\n";
            }
            else
            {
                std::cerr << "Не удалось записать contacts.txt.\n";
            }
        }
        else if (command == "4")
        {
            std::size_t index = 0;
            if (selectContact(book, index))
            {
                if (book.removeContact(index))
                {
                    std::cout << "Контакт удалён.\n";
                }
                else
                {
                    std::cerr << "Не удалось записать contacts.txt.\n";
                }
            }
        }
        else if (command == "5")
        {
            std::cout << "Введите часть имени или телефона: ";

            std::string query;
            if (!std::getline(std::cin, query))
            {
                break;
            }

            printSeparator();

            if (query.find_first_not_of(" \t\r\n") == std::string::npos)
            {
                std::cout << "Введите непустой запрос.\n";
                continue;
            }

            const auto matches = book.findContacts(query);
            if (matches.empty())
            {
                std::cout << "Совпадений нет.\n";
            }
            else
            {
                showContacts(matches);
            }
        }
        else
        {
            std::cout << "Выберите команду от 0 до 5.\n";
        }
    }

    printSeparator();
    return 0;
}