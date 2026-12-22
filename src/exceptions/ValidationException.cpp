#include "exceptions/ValidationException.h"

ValidationException::ValidationException(const std::string& message)
    : ShopException(message) {}
