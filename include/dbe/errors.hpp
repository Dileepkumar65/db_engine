#pragma once
#include <stdexcept>
#include <string>
namespace dbe {
class DbError : public std::runtime_error {
public:
    explicit DbError(const std::string& s) : std::runtime_error(s) {}
};
class ParseError : public DbError { public: using DbError::DbError; };
class RuntimeError : public DbError { public: using DbError::DbError; };
class IoError : public DbError { public: using DbError::DbError; };
class TypeError : public DbError { public: using DbError::DbError; };
}
