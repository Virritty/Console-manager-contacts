#include "ContactBook.hpp"

#include <algorithm>
#include <fstream>
#include <system_error>
#include <utility>

#ifdef _WIN32
#include <windows.h>
#endif

namespace
{
    std::string digitsOnly(const std::string& text)
    {
        std::string digits;

        for (char ch : text)
        {
            if (ch >= '0' && ch <= '9')
            {
                digits += ch;
            }
        }

        return digits;
    }

    // сортируем по имени и сохраняем порядок записей с одинаковыми именами
    void sortContactsByName(std::vector<Contact>& contacts)
    {
        std::stable_sort(contacts.begin(), contacts.end(),
            [](const Contact& first, const Contact& second)
            {
                return first.getName() < second.getName();
            });
    }
}

ContactBook::ContactBook(std::filesystem::path filename)
    : filename(std::move(filename))
{}

bool ContactBook::isValidField(const std::string& text)
{
    // проверяем, что поле заполнено и не содержит разделителей файла
    return text.find_first_not_of(" \t\r\n") != std::string::npos
        && text.find_first_of("\t\r\n") == std::string::npos
        && text.find('\0') == std::string::npos;
}

std::string ContactBook::formatPhone(const std::string& phone)
{
    // оставляем цифры и плюс, чтобы определить начало номера
    std::string cleaned;

    for (char ch : phone)
    {
        if ((ch >= '0' && ch <= '9') || ch == '+')
        {
            cleaned += ch;
        }
    }

    std::string prefix;

    if (cleaned.compare(0, 2, "+7") == 0)
    {
        prefix = "+7";
    }
    else if (!cleaned.empty() && cleaned[0] == '8')
    {
        prefix = "8";
    }
    else
    {
        return "";
    }

    // после префикса должно быть ровно десять цифр
    const std::string number = cleaned.substr(prefix.size());
    if (number.size() != 10 ||
        number.find_first_not_of("0123456789") != std::string::npos)
    {
        return "";
    }

    return prefix + " (" + number.substr(0, 3) + ") "
        + number.substr(3, 3) + "-"
        + number.substr(6, 2) + "-"
        + number.substr(8, 2);
}

bool ContactBook::loadContacts()
{
    std::ifstream file(filename, std::ios::binary);

    if (!file)
    {
        // при первом запуске файла может ещё не быть
        std::error_code error;
        if (std::filesystem::exists(filename, error) || error)
        {
            return false;
        }

        contacts.clear();
        return true;
    }

    std::vector<Contact> loaded;
    std::string line;

    while (std::getline(file, line))
    {
        // поддерживаем старые файлы с переносами строк Windows
        if (!line.empty() && line.back() == '\r')
        {
            line.pop_back();
        }

        const auto separator = line.find('\t');
        if (separator == std::string::npos)
        {
            return false;
        }

        const std::string name = line.substr(0, separator);
        const std::string phone = line.substr(separator + 1);

        if (!isValidField(name) || !isValidField(phone))
        {
            return false;
        }

        // приводим подходящие старые номера к маске
        const std::string formatted = formatPhone(phone);
        loaded.emplace_back(name, formatted.empty() ? phone : formatted);
    }

    if (!file.eof() || file.bad())
    {
        return false;
    }

    sortContactsByName(loaded);
    contacts.swap(loaded);
    return true;
}

bool ContactBook::saveContacts(const std::vector<Contact>& updated) const
{
    auto temporaryFile = filename;
    temporaryFile += ".tmp";

    std::ofstream file(temporaryFile, std::ios::binary);
    if (!file)
    {
        return false;
    }

    // один контакт на строку, между полями табуляция
    for (const Contact& contact : updated)
    {
        file << contact.getName() << '\t' << contact.getPhone() << '\n';
    }

    file.close();

    // заменяем основной файл только после успешной записи
    if (file)
    {
#ifdef _WIN32
        if (MoveFileExW(temporaryFile.c_str(), filename.c_str(),
            MOVEFILE_REPLACE_EXISTING))
        {
            return true;
        }
#else
        std::error_code error;
        std::filesystem::rename(temporaryFile, filename, error);
        if (!error)
        {
            return true;
        }
#endif
    }

    std::error_code error;
    std::filesystem::remove(temporaryFile, error);
    return false;
}

bool ContactBook::addContact(const std::string& name, const std::string& phone)
{
    const std::string formatted = formatPhone(phone);
    if (!isValidField(name) || formatted.empty())
    {
        return false;
    }

    auto updated = contacts;
    updated.emplace_back(name, formatted);
    sortContactsByName(updated);

    if (!saveContacts(updated))
    {
        return false;
    }

    contacts.swap(updated);
    return true;
}

bool ContactBook::editContact(std::size_t index, const std::string& name,
    const std::string& phone)
{
    const std::string formatted = formatPhone(phone);
    if (index >= contacts.size() || !isValidField(name) || formatted.empty())
    {
        return false;
    }

    auto updated = contacts;
    updated[index] = Contact(name, formatted);
    sortContactsByName(updated);

    if (!saveContacts(updated))
    {
        return false;
    }

    contacts.swap(updated);
    return true;
}

bool ContactBook::removeContact(std::size_t index)
{
    if (index >= contacts.size())
    {
        return false;
    }

    auto updated = contacts;
    updated.erase(updated.begin() + static_cast<std::ptrdiff_t>(index));

    if (!saveContacts(updated))
    {
        return false;
    }

    contacts.swap(updated);
    return true;
}

const std::vector<Contact>& ContactBook::getContacts() const
{
    return contacts;
}

std::vector<Contact> ContactBook::findContacts(const std::string& query) const
{
    std::vector<Contact> matches;

    if (query.find_first_not_of(" \t\r\n") == std::string::npos)
    {
        return matches;
    }

    // для поиска по телефону сравниваем цифры без пробелов и дефисов
    const std::string queryDigits = digitsOnly(query);
    const bool phoneQuery = !queryDigits.empty()
        && query.find_first_not_of("0123456789+()- .\t") == std::string::npos;

    for (const Contact& contact : contacts)
    {
        const bool nameMatches =
            contact.getName().find(query) != std::string::npos;

        const bool phoneMatches =
            contact.getPhone().find(query) != std::string::npos
            || (phoneQuery && digitsOnly(contact.getPhone()).find(queryDigits)
                != std::string::npos);

        if (nameMatches || phoneMatches)
        {
            matches.push_back(contact);
        }
    }

    return matches;
}