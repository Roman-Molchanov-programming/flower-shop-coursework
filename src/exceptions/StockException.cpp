#include "exceptions/StockException.h"

StockException::StockException(const std::string& message)
    : ShopException(message) {}
