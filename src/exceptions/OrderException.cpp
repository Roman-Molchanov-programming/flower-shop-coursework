#include "exceptions/OrderException.h"

OrderException::OrderException(const std::string& message)
    : ShopException(message) {}
