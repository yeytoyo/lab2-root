#pragma once

// Минимальный фреймворк модульных тестов без внешних зависимостей.
// Тест регистрируется макросом TEST(имя) { ... }, проверки — CHECK / CHECK_EQ / CHECK_THROWS.

#include <exception>
#include <functional>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

namespace testing {

struct TestCase {
    std::string name;
    std::function<void()> body;
};

inline std::vector<TestCase>& registry() {
    static std::vector<TestCase> tests;
    return tests;
}

inline int& failures() {
    static int count = 0;
    return count;
}

struct Registrar {
    Registrar(std::string name, std::function<void()> body) {
        registry().push_back({std::move(name), std::move(body)});
    }
};

inline void fail(const char* file, int line, const std::string& message) {
    ++failures();
    std::cerr << "    " << file << ':' << line << ": " << message << '\n';
}

template <class A, class B>
void checkEqual(const A& actual, const B& expected, const char* actualText,
                const char* expectedText, const char* file, int line) {
    if (!(actual == expected)) {
        std::ostringstream text;
        text << actualText << " == " << expectedText << " (получено: " << actual
             << ", ожидалось: " << expected << ")";
        fail(file, line, text.str());
    }
}

inline int runAll() {
    int failedTests = 0;
    for (const TestCase& test : registry()) {
        const int before = failures();
        try {
            test.body();
        } catch (const std::exception& error) {
            fail(__FILE__, __LINE__, std::string("исключение: ") + error.what());
        } catch (...) {
            fail(__FILE__, __LINE__, "неизвестное исключение");
        }
        const bool ok = failures() == before;
        std::cout << (ok ? "[ OK ] " : "[FAIL] ") << test.name << '\n';
        if (!ok) {
            ++failedTests;
        }
    }
    std::cout << registry().size() - failedTests << '/' << registry().size() << " тестов пройдено\n";
    return failedTests == 0 ? 0 : 1;
}

}  // namespace testing

#define TEST(name)                                                              \
    static void test_##name();                                                  \
    static ::testing::Registrar registrar_##name(#name, test_##name);           \
    static void test_##name()

#define CHECK(condition)                                                        \
    do {                                                                        \
        if (!(condition)) ::testing::fail(__FILE__, __LINE__, #condition);      \
    } while (0)

#define CHECK_EQ(actual, expected) \
    ::testing::checkEqual((actual), (expected), #actual, #expected, __FILE__, __LINE__)

#define CHECK_THROWS(expression)                                                \
    do {                                                                        \
        bool thrown = false;                                                    \
        try {                                                                   \
            (void)(expression);                                                 \
        } catch (...) {                                                         \
            thrown = true;                                                      \
        }                                                                       \
        if (!thrown) ::testing::fail(__FILE__, __LINE__, "нет исключения: " #expression); \
    } while (0)

#define TEST_MAIN() \
    int main() { return ::testing::runAll(); }
