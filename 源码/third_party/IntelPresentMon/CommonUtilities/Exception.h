#pragma once
#include <stdexcept>
#include <string>
namespace pmon::util {
class Exception : public std::runtime_error { public: explicit Exception(const std::string& s) : std::runtime_error(s) {} };
template <class E> E Except(const std::string& s) { return E(s); }
}
#define PM_DEFINE_EX(name) class name : public ::pmon::util::Exception { public: using Exception::Exception; }
