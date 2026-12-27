#include <polyglot/writer.hpp>
#include <polyglot/codec/binary_float_le.hpp>
#include <polyglot/codec/binary_integer_le.hpp>

#include <cstdint>
#include <array>

namespace size = polyglot::size;
using polyglot::set;

using u8 = polyglot::codec::bin::integer_le<std::uint8_t>;
using byte = polyglot::value<std::uint8_t, size::fixed<1>, u8>;
using number = polyglot::value<float, size::fixed<4>, polyglot::codec::bin::float_le<float>>;
using pair_frame = polyglot::frame<polyglot::field<1, byte>, polyglot::field<2, number>>;

std::array<std::uint8_t, 64> output;

template<typename Frame, typename Callback>
void write(Callback callback)
{
  polyglot::writer writer{Frame{}, callback};
  static_cast<void>(writer.process(output));
}

void instantiate()
{
#if defined(POLYGLOT_CASE_MISSING_FIELD)
  write<pair_frame>([](auto& data) { data.fill(set<1>(1)); });
#elif defined(POLYGLOT_CASE_REPEATED_FIELD)
  write<pair_frame>([](auto& data) { data.fill(set<1>(1), set<2>(1.5F), set<1>(2)); });
#elif defined(POLYGLOT_CASE_UNKNOWN_FIELD)
  write<pair_frame>([](auto& data) { data.fill(set<1>(1), set<2>(1.5F), set<3>(2)); });
#elif defined(POLYGLOT_CASE_NARROWING_VALUE)
  write<pair_frame>([](auto& data) { data.fill(set<1>(1), set<2>(1.5)); });
#elif defined(POLYGLOT_CASE_STORED_SET)
  write<pair_frame>([](auto& data)
  {
    auto stored = set<2>(1.5F);
    data.fill(set<1>(1), stored);
  });
#elif defined(POLYGLOT_CASE_WRITER_REJECTED_SCHEMA)
  write<polyglot::frame<polyglot::field<1, polyglot::bytes<size::to_region_end>>>>([](auto& data) { data.fill(set<1>(output)); });
#elif defined(POLYGLOT_CASE_WRITER_CALLBACK)
  write<pair_frame>([](int) {});
#else
#error Unknown negative writer test
#endif
}
