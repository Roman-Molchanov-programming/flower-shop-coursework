#include "exceptions/ShopException.h"
#include <utility>

ShopException::ShopException(std::string message)
    : message(std::move(message)) {}

const char* ShopException::what() const noexcept {
    return message.c_str();
}

const std::string& ShopException::getMessage() const noexcept {
    return message;
}
