#include "Employee.h"
#include <QCryptographicHash>
#include <QRandomGenerator>
#include <QString>
#include <utility>

Employee::Employee(std::string lastName,
                   std::string firstName,
                   std::string middleName,
                   std::string phone,
                   std::string position,
                   std::string shift,
                   EmployeeRole role,
                   std::string login,
                   std::string passwordHash,
                   std::string passwordSalt)
    : Person(std::move(lastName), std::move(firstName), std::move(middleName), std::move(phone)),
      position(std::move(position)),
      shift(std::move(shift)),
      role(role),
      login(std::move(login)),
      passwordHash(std::move(passwordHash)),
      passwordSalt(std::move(passwordSalt)) {}

const std::string& Employee::getPosition() const noexcept {
    return position;
}

const std::string& Employee::getShift() const noexcept {
    return shift;
}

void Employee::assignShift(const std::string& newShift) {
    shift = newShift;
}

EmployeeRole Employee::getRole() const noexcept {
    return role;
}

void Employee::setRole(EmployeeRole newRole) noexcept {
    role = newRole;
}

const std::string& Employee::getLogin() const noexcept {
    return login;
}

void Employee::setLogin(const std::string& newLogin) {
    login = newLogin;
}

const std::string& Employee::getPasswordHash() const noexcept {
    return passwordHash;
}

const std::string& Employee::getPasswordSalt() const noexcept {
    return passwordSalt;
}

void Employee::setPasswordHash(const std::string& hashHex, const std::string& saltHex) {
    passwordHash = hashHex;
    passwordSalt = saltHex;
}

void Employee::setPassword(const std::string& rawPassword) {
    const std::string salt = generateRandomSalt();
    const std::string hash = hashWithSalt(salt, rawPassword);
    setPasswordHash(hash, salt);
}

bool Employee::verifyPassword(const std::string& rawPassword) const {
    if (passwordHash.empty() || passwordSalt.empty()) {
        return false;
    }
    return hashWithSalt(passwordSalt, rawPassword) == passwordHash;
}

std::string Employee::hashWithSalt(const std::string& saltHex, const std::string& rawPassword) {
    QByteArray payload;
    payload.append(QByteArray::fromStdString(saltHex));
    payload.append(QByteArray::fromStdString(rawPassword));
    const QByteArray digest = QCryptographicHash::hash(payload, QCryptographicHash::Sha256).toHex();
    return digest.toStdString();
}

std::string Employee::generateRandomSalt() {
    auto* rng = QRandomGenerator::global();
    const quint32 a = rng->generate();
    const quint32 b = rng->generate();
    const QString hex = QString("%1%2")
                            .arg(a, 8, 16, QChar('0'))
                            .arg(b, 8, 16, QChar('0'));
    return hex.toStdString();
}

bool Employee::operator==(const Employee& other) const noexcept {
    if (!login.empty() && !other.login.empty()) {
        return login == other.login;
    }
    return getFullName() == other.getFullName() && getPhone() == other.getPhone();
}
