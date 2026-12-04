#pragma once
#include <algorithm>
#include <string>
#include <vector>

struct Arrangement {
    char order[33] = "ABCD";
    int size = 4;
    int pattern(int position) const { return order[position % size] - 'A'; }
    bool assign(const wchar_t* input) {
        std::string parsed;
        for (; *input; ++input) {
            wchar_t c = *input;
            if (c == L' ' || c == L',') continue;
            if (c >= L'a' && c <= L'h') c -= L'a' - L'A';
            if (c < L'A' || c > L'H' || parsed.size() == 32) return false;
            parsed.push_back(static_cast<char>(c));
        }
        if (parsed.empty()) return false;
        size = (int)parsed.size();
        std::copy(parsed.begin(), parsed.end(), order);
        order[size] = 0;
        return true;
    }
};
