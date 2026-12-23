#pragma once

#include <iterator>
#include <charconv>
#include <optional>
#include <string>
#include <string_view>
#include <vector>
#include "../../json.hpp"

namespace TaskVariant {

using std::string;

struct Input {
    long long number = 0;
    std::optional<long long> iterations;
    std::string error;
};

struct Output {
    std::vector<std::string> lines;
    std::string server_started_at{};  // Время запуска процесса сервера.
};

inline Input parse(const std::string& body) {
    Input in;
    auto pos = body.data();
    const auto end = pos + body.size();
    auto skip = [&] {
        while (pos != end && std::string_view(" \t\r\n").find(*pos)
                                 != std::string_view::npos) ++pos;
    };
    auto take = [&](char ch) {
        skip();
        if (pos == end || *pos != ch) return false;
        ++pos;
        return true;
    };
    auto integer = [&](long long& value) {
        skip();
        const auto start = pos;
        const auto result = std::from_chars(pos, end, value);
        if (result.ec != std::errc{}) return false;
        pos = result.ptr;
        const auto digits = start + (*start == '-' ? 1 : 0);
        return *digits != '0' || pos == digits + 1;
    };

    auto fields = [&] {
        if (!take('[') || !integer(in.number)) return false;
        if (take(',')) {
            long long count = 0;
            if (!integer(count)) return false;
            in.iterations = count;
        }
        if (!take(']')) return false;
        skip();
        return pos == end;
    };
    if (!fields()) in.error = "Ожидается массив [n] или [n, k] из целых чисел";
    return in;
}

inline std::string validate(const Input& in) {
    if (!in.error.empty()) return in.error;
    if (in.number < 0 || in.number > 1000000000LL)
        return "Исходное число должно быть от 0 до 1000000000";
    if (in.iterations && (*in.iterations < 1 || *in.iterations > 1000))
        return "Количество итераций должно быть от 1 до 1000";
    return {};
}

struct Analysis {
    string reversed;
    bool palindrome;
    long long difference;
};

// Вход и выход — десятичные записи без лишних нулей слева.
inline string reverseNumber(const string& x) {
    string r;
    for (auto it = x.rbegin(); it != x.rend(); ++it) {
        if (!r.empty() || *it != '0') r += *it;
    }
    return r.empty() ? "0" : r;
}

inline Analysis analyze(int n) {
    string x = std::to_string(n);
    string r = reverseNumber(x);
    return {r, x == r, n - std::stoll(r)};
}

// Сложение справа налево с переносом в следующий разряд.
inline string addNumbers(const string& a, const string& b) {
    auto i = a.size();
    auto j = b.size();
    int carry = 0;
    string digits;
    while (i > 0 || j > 0 || carry != 0) {
        int sum = carry;
        if (i > 0) sum += a[--i] - '0';
        if (j > 0) sum += b[--j] - '0';
        digits += static_cast<char>('0' + sum % 10);
        carry = sum / 10;
    }
    return string(digits.rbegin(), digits.rend());
}

inline Output calculate(const Input& in) {
    const auto n = static_cast<int>(in.number);
    const Analysis result = analyze(n);
    Output out{{
        "Обратное число: " + result.reversed,
        string("Палиндром: ") + (result.palindrome ? "true" : "false"),
        "Разность: " + std::to_string(result.difference)
    }};
    if (!in.iterations) return out;

    string x = std::to_string(n);
    string r = result.reversed;
    int step = 0;
    while (x != r && step < *in.iterations) {
        x = addNumbers(x, r);
        ++step;
        r = reverseNumber(x);
        out.lines.push_back("Шаг " + std::to_string(step) + ": " + x
            + (x == r ? " = " : " != ") + r);
    }
    if (x == r)
        out.lines.push_back("Найден палиндром: " + x
            + " (шаг " + std::to_string(step) + ")");
    else
        out.lines.push_back("Достигнут предел итераций: "
            + std::to_string(step) + ". Палиндром не найден");
    return out;
}

inline std::string to_json(const Output& out) {
    JArr array;
    for (const auto& line : out.lines) array.add("\"" + jesc(line) + "\"");
    JObj result;
    result.str("server_started_at", out.server_started_at);
    result.raw("lines", array.str());
    return result.str();
}

} // namespace TaskVariant
