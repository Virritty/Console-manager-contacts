#include "ContactBook.hpp"

#include <gtest/gtest.h>

#include <chrono>
#include <filesystem>
#include <fstream>
#include <string>
#include <system_error>

namespace
{
    class ContactBookTests : public ::testing::Test
    {
    protected:
        std::filesystem::path folder;
        std::filesystem::path filename;

        void SetUp() override
        {
            const auto time = std::chrono::steady_clock::now()
                .time_since_epoch().count();
            const auto root = std::filesystem::temp_directory_path();
            const auto prefix = "ContactBookTests-" + std::to_string(time);

            // каждый тест получает свою папку и свой файл контактов
            for (int attempt = 0; attempt < 100; ++attempt)
            {
                const auto candidate =
                    root / (prefix + "-" + std::to_string(attempt));

                std::error_code error;
                if (std::filesystem::create_directory(candidate, error))
                {
                    folder = candidate;
                    filename = folder / "contacts.txt";
                    return;
                }

                ASSERT_FALSE(error) << error.message();
            }

            FAIL() << "Could not create a temporary folder";
        }

        void TearDown() override
        {
            if (!folder.empty())
            {
                std::error_code error;
                std::filesystem::remove_all(folder, error);
                EXPECT_FALSE(error) << error.message();
            }
        }
    };

    // приводим телефон к маске и сохраняем исходный префикс
    TEST(PhoneTests, FormatsBothPrefixes)
    {
        EXPECT_EQ(ContactBook::formatPhone("+7 (999) 123 45.67"),
            "+7 (999) 123-45-67");
        EXPECT_EQ(ContactBook::formatPhone("8 999 1234567"),
            "8 (999) 123-45-67");
    }

    // отклоняем короткий номер, лишнюю цифру и неправильный префикс
    TEST(PhoneTests, RejectsInvalidNumbers)
    {
        EXPECT_TRUE(ContactBook::formatPhone("8 999 123 45").empty());
        EXPECT_TRUE(ContactBook::formatPhone("+7 999 123 45 678").empty());
        EXPECT_TRUE(ContactBook::formatPhone("+1 999 123 45 67").empty());
        EXPECT_TRUE(ContactBook::formatPhone("").empty());
    }

    // при первом запуске без файла список пустой
    TEST_F(ContactBookTests, StartsEmptyWhenFileIsMissing)
    {
        ContactBook book(filename);

        EXPECT_TRUE(book.loadContacts());
        EXPECT_TRUE(book.getContacts().empty());
    }

    // добавляем контакты вразнобой и проверяем порядок и маску после загрузки
    TEST_F(ContactBookTests, AddsSortsAndSavesContacts)
    {
        ContactBook book(filename);
        ASSERT_TRUE(book.addContact("Zoya", "8 900 000 00 04"));
        ASSERT_TRUE(book.addContact("Anna", "+7 (900) 000 00.02"));
        ASSERT_TRUE(book.addContact("Anna", "8 900 000 00 01"));

        const auto& contacts = book.getContacts();
        ASSERT_EQ(contacts.size(), 3u);
        EXPECT_EQ(contacts[0].getName(), "Anna");
        EXPECT_EQ(contacts[0].getPhone(), "+7 (900) 000-00-02");
        EXPECT_EQ(contacts[1].getName(), "Anna");
        EXPECT_EQ(contacts[1].getPhone(), "8 (900) 000-00-01");
        EXPECT_EQ(contacts[2].getName(), "Zoya");

        ContactBook reopened(filename);
        ASSERT_TRUE(reopened.loadContacts());
        const auto& saved = reopened.getContacts();
        ASSERT_EQ(saved.size(), contacts.size());

        for (std::size_t i = 0; i < contacts.size(); ++i)
        {
            EXPECT_EQ(saved[i].getName(), contacts[i].getName());
            EXPECT_EQ(saved[i].getPhone(), contacts[i].getPhone());
        }
    }

    // загружаем старый список вразнобой и проверяем автоматическую сортировку
    TEST_F(ContactBookTests, SortsContactsWhenLoading)
    {
        {
            std::ofstream file(filename);
            ASSERT_TRUE(file.is_open());
            file << "Zoya\t8 900 000 00 04\n"
                << "Anna\t001\n";
            file.close();
            ASSERT_TRUE(file.good());
        }

        ContactBook book(filename);
        ASSERT_TRUE(book.loadContacts());
        ASSERT_EQ(book.getContacts().size(), 2u);

        EXPECT_EQ(book.getContacts()[0].getName(), "Anna");
        EXPECT_EQ(book.getContacts()[0].getPhone(), "001");
        EXPECT_EQ(book.getContacts()[1].getName(), "Zoya");
        EXPECT_EQ(book.getContacts()[1].getPhone(), "8 (900) 000-00-04");
    }

    // меняем второй контакт с одинаковым именем и проверяем его новое место
    TEST_F(ContactBookTests, EditsSelectedContactAndSortsAgain)
    {
        ContactBook book(filename);
        ASSERT_TRUE(book.addContact("Maria", "8 900 000 00 01"));
        ASSERT_TRUE(book.addContact("Maria", "8 900 000 00 02"));

        ASSERT_TRUE(book.editContact(1, "Anna", "+7 900 000 00 03"));

        ASSERT_EQ(book.getContacts().size(), 2u);
        EXPECT_EQ(book.getContacts()[0].getName(), "Anna");
        EXPECT_EQ(book.getContacts()[0].getPhone(), "+7 (900) 000-00-03");
        EXPECT_EQ(book.getContacts()[1].getName(), "Maria");
        EXPECT_EQ(book.getContacts()[1].getPhone(), "8 (900) 000-00-01");

        ContactBook reopened(filename);
        ASSERT_TRUE(reopened.loadContacts());
        ASSERT_EQ(reopened.getContacts().size(), 2u);
        EXPECT_EQ(reopened.getContacts()[0].getName(), "Anna");
        EXPECT_EQ(reopened.getContacts()[0].getPhone(), "+7 (900) 000-00-03");
    }

    // удаляем выбранный контакт, а затем проверяем удаление последней записи
    TEST_F(ContactBookTests, RemovesContactsAndSavesEmptyBook)
    {
        ContactBook book(filename);
        ASSERT_TRUE(book.addContact("Anna", "8 900 000 00 01"));
        ASSERT_TRUE(book.addContact("Maria", "8 900 000 00 02"));

        ASSERT_TRUE(book.removeContact(0));

        ContactBook reopened(filename);
        ASSERT_TRUE(reopened.loadContacts());
        ASSERT_EQ(reopened.getContacts().size(), 1u);
        EXPECT_EQ(reopened.getContacts()[0].getName(), "Maria");

        ASSERT_TRUE(reopened.removeContact(0));
        ASSERT_TRUE(reopened.loadContacts());
        EXPECT_TRUE(reopened.getContacts().empty());
    }

    // ищем по части имени и по цифрам телефона без разделителей
    TEST_F(ContactBookTests, FindsByPartialNameAndPhone)
    {
        ContactBook book(filename);
        ASSERT_TRUE(book.addContact("Anna", "+7 (999) 123-45-67"));
        ASSERT_TRUE(book.addContact("Ann", "8 (900) 123-45-67"));
        ASSERT_TRUE(book.addContact("Maria", "8 (900) 000-00-03"));

        const auto names = book.findContacts("Ann");
        ASSERT_EQ(names.size(), 2u);
        EXPECT_EQ(names[0].getName(), "Ann");
        EXPECT_EQ(names[1].getName(), "Anna");

        const auto phones = book.findContacts("1234567");
        ASSERT_EQ(phones.size(), 2u);
        EXPECT_EQ(phones[0].getName(), "Ann");
        EXPECT_EQ(phones[1].getName(), "Anna");

        EXPECT_TRUE(book.findContacts("xyz").empty());
        EXPECT_TRUE(book.findContacts(" ").empty());
    }

    // отклоняем неверное имя, телефон и индекс без изменения списка
    TEST_F(ContactBookTests, RejectsInvalidContactData)
    {
        ContactBook book(filename);
        ASSERT_TRUE(book.addContact("Anna", "8 900 000 00 01"));

        EXPECT_FALSE(book.addContact(" ", "8 900 000 00 02"));
        EXPECT_FALSE(book.addContact("Anna\tMaria", "8 900 000 00 02"));
        EXPECT_FALSE(book.addContact("Maria", "8 900"));
        EXPECT_FALSE(book.editContact(0, "Maria", "123"));
        EXPECT_FALSE(book.editContact(1, "Maria", "8 900 000 00 02"));
        EXPECT_FALSE(book.removeContact(1));

        ASSERT_EQ(book.getContacts().size(), 1u);
        EXPECT_EQ(book.getContacts()[0].getName(), "Anna");
        EXPECT_EQ(book.getContacts()[0].getPhone(), "8 (900) 000-00-01");
    }

    // при ошибке записи старая запись сохраняется в памяти и в файле
    TEST_F(ContactBookTests, FailedSaveKeepsPreviousContact)
    {
        ContactBook book(filename);
        ASSERT_TRUE(book.addContact("Anna", "8 900 000 00 01"));

        auto blockedPath = filename;
        blockedPath += ".tmp";
        ASSERT_TRUE(std::filesystem::create_directory(blockedPath));

        EXPECT_FALSE(book.addContact("Maria", "8 900 000 00 02"));
        EXPECT_FALSE(book.editContact(0, "Maria", "8 900 000 00 02"));
        EXPECT_FALSE(book.removeContact(0));

        ASSERT_EQ(book.getContacts().size(), 1u);
        EXPECT_EQ(book.getContacts()[0].getName(), "Anna");

        ContactBook reopened(filename);
        ASSERT_TRUE(reopened.loadContacts());
        ASSERT_EQ(reopened.getContacts().size(), 1u);
        EXPECT_EQ(reopened.getContacts()[0].getName(), "Anna");
        EXPECT_EQ(reopened.getContacts()[0].getPhone(), "8 (900) 000-00-01");
    }

    // повреждённый файл не заменяет список частично прочитанными данными
    TEST_F(ContactBookTests, FailedLoadKeepsPreviousContacts)
    {
        ContactBook book(filename);
        ASSERT_TRUE(book.addContact("Anna", "8 900 000 00 01"));

        {
            std::ofstream file(filename);
            ASSERT_TRUE(file.is_open());
            file << "Maria\t8 900 000 00 02\n"
                << "broken row\n";
            file.close();
            ASSERT_TRUE(file.good());
        }

        EXPECT_FALSE(book.loadContacts());
        ASSERT_EQ(book.getContacts().size(), 1u);
        EXPECT_EQ(book.getContacts()[0].getName(), "Anna");
        EXPECT_EQ(book.getContacts()[0].getPhone(), "8 (900) 000-00-01");
    }
}