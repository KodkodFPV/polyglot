#include <polyglot/writer.hpp>
#include <polyglot/codec/binary_float_le.hpp>
#include <polyglot/codec/binary_integer_le.hpp>
#include <polyglot/codec/ascii_text.hpp>

#include <cstdint>
#include <array>
#include <string_view>
#include <optional>

namespace size = polyglot::size;
namespace split = polyglot::split;
using polyglot::set;

using u8 = polyglot::codec::bin::integer_le<std::uint8_t>;
using byte = polyglot::value<std::uint8_t, size::fixed<1>, u8>;
using number = polyglot::value<float, size::fixed<4>, polyglot::codec::bin::float_le<float>>;
using pair_frame = polyglot::frame<polyglot::field<1, byte>, polyglot::field<2, number>>;

template<typename Policy, typename Split, typename... Fields>
using row_frame = polyglot::frame<polyglot::field<0, polyglot::tuple<Policy, Split, Fields...>>>;

using double_quote = size::quote<size::sequence<'"'>, size::sequence<'"'>, size::sequence<'\\'>>;
using brackets = size::quote<size::sequence<'['>, size::sequence<']'>>;
using quoted_text = polyglot::value<std::string_view, size::quoted<double_quote>, polyglot::codec::ascii::text>;
using quoted_frame = polyglot::frame<polyglot::field<1, quoted_text>, polyglot::field<2, byte>>;

using pair_tuple = polyglot::tuple<size::fixed<2>, split::implicit, polyglot::field<1, byte>, polyglot::field<2, byte>>;
using pairs_frame = polyglot::frame<polyglot::field<1, polyglot::list<pair_tuple, 0, 4, size::dynamic<1, u8>, split::implicit>>>;
using texts_frame = polyglot::frame<polyglot::field<1, polyglot::list<quoted_text, 0, 4, size::terminated<'\n'>, split::delimited<','>>>>;

struct point
{
  int x;
  int y;
};

using bytes_frame = row_frame<size::fixed<2>, split::implicit, polyglot::field<1, byte>, polyglot::field<2, byte>>;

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
#elif defined(POLYGLOT_CASE_MISSING_MEMBER)
  write<bytes_frame>([](auto& data) { data.fill(set<0>(set<1>(1))); });
#elif defined(POLYGLOT_CASE_UNKNOWN_MEMBER)
  write<bytes_frame>([](auto& data) { data.fill(set<0>(set<1>(1), set<2>(2), set<0>(3))); });
#elif defined(POLYGLOT_CASE_STORED_MEMBER)
  write<bytes_frame>([](auto& data)
  {
    auto stored = set<2>(2);
    data.fill(set<0>(set<1>(1), stored));
  });
#elif defined(POLYGLOT_CASE_PLAIN_MEMBERS)
  write<bytes_frame>([](auto& data) { data.fill(set<0>(1, 2)); });
#elif defined(POLYGLOT_CASE_SEVERAL_VALUES)
  write<bytes_frame>([](auto& data) { data.fill(set<0>(set<1>(1, 2), set<2>(3))); });
#elif defined(POLYGLOT_CASE_OMITTED_MEMBER)
  write<bytes_frame>([](auto& data) { data.fill(set<0>(set<1>(1), set<2>(std::nullopt))); });
#elif defined(POLYGLOT_CASE_OMITTED_FIELD)
  write<pair_frame>([](auto& data) { data.fill(set<1>(std::optional<int>{1}), set<2>(1.5F)); });
#elif defined(POLYGLOT_CASE_UNNAMED_QUOTES)
  write<quoted_frame>([](auto& data) { data.fill(set<1>("a"), set<2>(1)); });
#elif defined(POLYGLOT_CASE_UNLISTED_QUOTES)
  write<quoted_frame>([](auto& data) { data.fill(set<1, brackets>("a"), set<2>(1)); });
#elif defined(POLYGLOT_CASE_QUOTES_WITHOUT_POLICY)
  write<quoted_frame>([](auto& data) { data.fill(set<1, double_quote>("a"), set<2, double_quote>(1)); });
#elif defined(POLYGLOT_CASE_INCOMPLETE_ELEMENT)
  write<pairs_frame>([](auto& data) { data.fill(set<1>([](auto& list) { list.append(set<1>(1)); })); });
#elif defined(POLYGLOT_CASE_RANGE_OF_STRUCTURES)
  write<pairs_frame>([](auto& data) { data.fill(set<1>(std::array{point{1, 2}})); });
#elif defined(POLYGLOT_CASE_RANGE_WITHOUT_QUOTES)
  write<texts_frame>([](auto& data) { data.fill(set<1>(std::array{"a", "b"})); });
#elif defined(POLYGLOT_CASE_LIST_SOURCE)
  write<pairs_frame>([](auto& data) { data.fill(set<1>(5)); });
#else
#error Unknown negative writer test
#endif
}
