#include <catch2/catch_test_macros.hpp>

#include <elib/error.h>

#include <polyglot/codec/error.hpp>
#include <polyglot/schema/error.hpp>
#include <polyglot/decoder/error.hpp>
#include <polyglot/encoder/error.hpp>
#include <polyglot/frame_data/error.hpp>

#include <cstdint>
#include <type_traits>

namespace
{
  namespace err = polyglot::err;

  // Calls the function with every ID of every module, its number, and the context of its module.
  void for_each_id(auto check)
  {
    auto visit = [&]<typename Module>(Module last, std::uint32_t context)
    {
      for (int number = 1; number <= static_cast<int>(last); ++number)
      {
        INFO("context " << context << ", number " << number);
        check(static_cast<Module>(number), number, context);
      }
    };

    visit(err::codec::output_buffer_too_small, 0x504C4743);
    visit(err::field::output_buffer_too_small, 0x504C4746);
    visit(err::decoder::invalid_size, 0x504C4744);
    visit(err::encoder::invalid_size, 0x504C4745);
    visit(err::data::output_buffer_too_small, 0x504C4756);
  }
}

TEST_CASE("every ID is a failure with a number that is not 0")
{
  int count = 0;
  for_each_id([&](auto value, int number, std::uint32_t)
  {
    ++count;
    const elib::error error = value;
    CHECK(error.raw() == number);
    CHECK(error.failure());
  });
  CHECK(count == 25);

  STATIC_CHECK(static_cast<int>(err::codec::invalid_size) == 1);
  STATIC_CHECK(static_cast<int>(err::field::invalid_start) == 1);
  STATIC_CHECK(static_cast<int>(err::decoder::frame_not_ready) == 1);
  STATIC_CHECK(static_cast<int>(err::encoder::value_out_of_range) == 1);
  STATIC_CHECK(static_cast<int>(err::data::omitted) == 1);
}

TEST_CASE("every ID has a text")
{
  for_each_id([](auto value, int, std::uint32_t) { CHECK_FALSE(elib::error{value}.message().empty()); });
}

TEST_CASE("every ID becomes a common code with the context of its module")
{
  for_each_id([](auto value, int number, std::uint32_t context)
  {
    const elib::error_code_ext code = elib::error{value};
    CHECK(code.failure());
    CHECK(code.value() == number);
    CHECK(code.context() == context);
    CHECK(code.context() >> 8 == 0x504C47);
    CHECK(code.description().compare(elib::error{value}.message()) == 0);
  });
}

TEST_CASE("equal numbers of two modules are different errors")
{
  for_each_id([](auto first, int first_number, std::uint32_t)
  {
    for_each_id([&](auto second, int second_number, std::uint32_t)
    {
      if constexpr (!std::is_same_v<decltype(first), decltype(second)>)
        if (first_number == second_number)
          CHECK_FALSE(elib::error_code_ext{first} == elib::error_code_ext{second});
    });
  });
}
