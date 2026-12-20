#include <polyglot/schema/fields/containers.hpp>
#include <polyglot/parser.hpp>
#include <polyglot/codec/ascii_float.hpp>

#include <charconv>

namespace size = polyglot::size;

void instantiate()
{
#if defined(POLYGLOT_CASE_invalid_callback)
  polyglot::Frame<polyglot::Field<1, polyglot::Bytes<size::Fixed<1>>>> frame{{}};
  polyglot::Parser parser{frame, [](int) {}};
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
