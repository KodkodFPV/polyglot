#include <polyglot/schema/fields/containers.hpp>
#include <polyglot/parser.hpp>
#include <polyglot/codec/ascii_float.hpp>
#include <polyglot/codec/binary_integer_le.hpp>

#include <charconv>

namespace size = polyglot::size;

void instantiate()
{
#if defined(POLYGLOT_CASE_INVALID_CALLBACK)
  polyglot::frame<polyglot::field<1, polyglot::bytes<size::fixed<1>>>> frame{{}};
  polyglot::parser parser{frame, [](int) {}};
#elif defined(POLYGLOT_CASE_CALLBACK_MISSES_MESSAGE)
  using byte = polyglot::field<1, polyglot::bytes<size::fixed<1>>>;
  using first = polyglot::content<polyglot::match::equals<2, 1>, byte>;
  using second = polyglot::content<polyglot::match::always, byte>;
  using frame_type = polyglot::frame<polyglot::field<2, polyglot::value<std::uint8_t, size::fixed<1>, polyglot::codec::bin::integer_le<std::uint8_t>>>, polyglot::contents<first, second>>;
  polyglot::parser parser{frame_type{{}, {}}, [](const polyglot::frame_data<frame_type, first>&) {}};
#elif defined(POLYGLOT_CASE_MISSING_BYTES_POLICY)
  polyglot::field<1, polyglot::bytes<>> invalid;
#elif defined(POLYGLOT_CASE_NEGATIVE_FLOAT_PRECISION)
  polyglot::codec::ascii::floating_point<float, std::chars_format::general, -1> invalid;
#elif defined(POLYGLOT_CASE_HEX_FLOAT_FORMAT)
  polyglot::codec::ascii::floating_point<float, std::chars_format::hex> invalid;
#else
#error Unknown negative API test
#endif
}
