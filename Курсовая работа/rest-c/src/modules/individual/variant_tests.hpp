#pragma once
#include "variant_mine.hpp"

namespace Individual {
struct VariantCase {
    const char* input;
    int expected_lines;
    const char* expected_last;
};

inline constexpr VariantCase variant_cases[] = {
    {"[12345]", 3, "Разность: -41976"},
    {"[1221]", 3, "Разность: 0"},
    {"[1200]", 3, "Разность: 1179"},
    {"[19, 2]", 6, "Найден палиндром: 121 (шаг 2)"},
    {"[19, 1]", 5, "Достигнут предел итераций: 1. Палиндром не найден"},
    {"[121, 3]", 4, "Найден палиндром: 121 (шаг 0)"},
    {"[0]", 3, "Разность: 0"},
    {"[1000000000]", 3, "Разность: 999999999"},
    {"[10, 1]", 5, "Найден палиндром: 11 (шаг 1)"},
    {"[196, 1000]", 1004,
        "Достигнут предел итераций: 1000. Палиндром не найден"},
    {"[-1]", 0, "Исходное число должно быть от 0 до 1000000000"},
    {"[1000000001]", 0, "Исходное число должно быть от 0 до 1000000000"},
    {"[19, 0]", 0, "Количество итераций должно быть от 1 до 1000"},
    {"[19, 1001]", 0, "Количество итераций должно быть от 1 до 1000"},
    {"[1.5]", 0, nullptr},
    {"[\"19\"]", 0, nullptr},
    {"[true]", 0, nullptr},
    {"[]", 0, nullptr},
    {"[19,]", 0, nullptr},
    {"[19,1,2]", 0, nullptr}
};

inline std::string variant_test_report() {
    JArr cases;
    int passed = 0;
    for (const auto& test : variant_cases) {
        const auto in = TaskVariant::parse(test.input);
        const auto error = TaskVariant::validate(in);
        bool ok;
        if (!test.expected_lines) {
            ok = !error.empty()
                && (!test.expected_last || error == test.expected_last);
        } else if (error.empty()) {
            const auto out = TaskVariant::calculate(in);
            ok = int(out.lines.size()) == test.expected_lines
                && out.lines.back() == test.expected_last;
        } else {
            ok = false;
        }
        passed += ok;
        JObj row;
        row.str("input", test.input);
        row.str("result", ok ? "PASSED" : "FAILED");
        cases.add(row.str());
    }
    JObj report;
    report.int_("total", std::size(variant_cases));
    report.int_("passed", passed);
    report.raw("cases", cases.str());
    return report.str();
}
} // namespace Individual
