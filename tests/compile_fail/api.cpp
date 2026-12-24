#include <polyglot/schema/fields/containers.hpp>
#include <polyglot/parser.hpp>
#include <polyglot/codec/ascii_float.hpp>
#include <polyglot/codec/binary_integer_le.hpp>

#include <charconv>

namespace size = polyglot::size;

void instantiate()
{
#if defined(POLYGLOT_CASE_invalid_callback)
  polyglot::Frame<polyglot::Field<1, polyglot::Bytes<size::Fixed<1>>>> frame{{}};
  polyglot::Parser parser{frame, [](int) {}};
#elif defined(POLYGLOT_CASE_callback_misses_message)
  using Byte = polyglot::Field<1, polyglot::Bytes<size::Fixed<1>>>;
  using First = polyglot::Content<polyglot::match::Equals<2, 1>, Byte>;
  using Second = polyglot::Content<polyglot::match::Always, Byte>;
  using Frame = polyglot::Frame<polyglot::Field<2, polyglot::Value<std::uint8_t, size::Fixed<1>, polyglot::codec::bin::IntegerLE<std::uint8_t>>>, polyglot::Contents<First, Second>>;
  polyglot::Parser parser{Frame{{}, {}}, [](const polyglot::FrameData<Frame, First>&) {}};
#elif defined(POLYGLOT_CASE_missing_bytes_policy)
  polyglot::Field<1, polyglot::Bytes<>> invalid;
#elif defined(POLYGLOT_CASE_negative_float_precision)
  polyglot::codec::ascii::Float<float, std::chars_format::general, -1> invalid;
#elif defined(POLYGLOT_CASE_hex_float_format)
  polyglot::codec::ascii::Float<float, std::chars_format::hex> invalid;
#else
#error Unknown negative API test
#endif
}
