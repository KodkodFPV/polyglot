#pragma once

#include <catch2/catch_tostring.hpp>

#include <polyglot/error.hpp>

#include <string>

// Shows the text of an error in a failed check. Every file that compares error() with an ID includes this.
template<>
struct Catch::StringMaker<polyglot::error>
{
  static std::string convert(polyglot::error error) { return std::string{error.description()}; }
};

template<typename Module>
struct Catch::StringMaker<elib::error<Module>>
{
  static std::string convert(elib::error<Module> error) { return std::string{error.message()}; }
};
