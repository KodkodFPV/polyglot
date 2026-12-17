#include <polyglot/schema/check/structure.hpp>
#include <polyglot/codec/binary_integer_le.hpp>

#include "checksum.hpp"

#include <cstdint>
#include <type_traits>

namespace field = polyglot::schema::field;
namespace size = polyglot::schema::size;
using U8 = polyglot::codec::bin::IntegerLE<std::uint8_t>;

template<typename... Fields>
consteval bool valid_structure()
{
  polyglot::schema::check::validate_structure(std::type_identity<polyglot::schema::Frame<Fields...>>{});
  return true;
}

namespace empty_fields
{
  static_assert(valid_structure<field::Bytes<1, size::Fixed<0>>, field::Bytes<2, size::Fixed<1>>>());
  static_assert(valid_structure<field::Bytes<1, size::Fixed<0>>, field::Stop<'!'>>());
  static_assert(valid_structure<field::Enum<int, 1, size::Fixed<0>, field::Case<0>>, field::Stop<'!'>>());
  static_assert(valid_structure<field::Enum<int, 1, size::LongestMatch, field::Case<0>>>());
}

namespace enum_policies
{
  using Fixed = field::Enum<int, 7, size::Fixed<2>, field::Case<1, 'A'>>;
  using Dynamic = field::Enum<int, 8, size::Dynamic<1, U8>, field::Case<1, 'A'>>;
  using Terminated = field::Enum<int, 9, size::Terminated<';'>, field::Case<1, 'A'>>;
  using Remaining = field::Enum<int, 10, size::Remaining, field::Case<1, 'A'>>;
  using Shortest = field::Enum<int, 11, size::ShortestMatch, field::Case<0>, field::Case<1, 'A'>>;
  using Longest = field::Enum<unsigned, 12, size::LongestMatch, field::Case<0u, 'A'>, field::Case<1u, 'A', 'B'>>;
  static_assert(valid_structure<field::Bytes<7, size::Fixed<1>>, field::Value<std::uint8_t, 7, size::Fixed<1>, U8>, Fixed, Dynamic, Terminated, Shortest, Longest, Remaining, field::Stop<'!'>>());
}

namespace enum_sequences
{
  using Padded = field::Enum<int, 1, size::Fixed<4>, field::Case<0>, field::Case<1, 'A'>, field::Case<2, 'A', 0, 'B'>>;
  using Exact = field::Enum<int, 1, size::Terminated<';'>, field::Case<0, 'A'>, field::Case<1, 'A', 0>, field::Case<2>, field::Case<3, 0>>;
  static_assert(valid_structure<Padded>());
  static_assert(valid_structure<Exact>());
}

namespace remaining_boundaries
{
  using Payload = field::Bytes<1, size::Remaining>;
  static_assert(valid_structure<field::Length<1, 2, 1, U8>, Payload, field::Value<std::uint8_t, 1, size::Fixed<1>, U8>>());
  static_assert(valid_structure<Payload, field::Checksum<0, 0, 1, std::uint8_t, U8, checksum8>, field::Stop<'!'>>());
  static_assert(valid_structure<Payload, field::Stop<'!'>, field::Delimiter<'\n'>>());
  static_assert(valid_structure<Payload, field::Delimiter<'\n'>>());
  // Length may follow Remaining when a marker supplies its boundary.
  static_assert(valid_structure<Payload, field::Length<0, 0, 1, U8>, field::Stop<'!'>>());
}
