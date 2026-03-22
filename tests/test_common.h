#pragma once

#include <stdexcept>
#include <string>

inline void Expect(bool condition, const std::string& message) {
    if (condition == false) {
        throw std::runtime_error(message);
    }
}
