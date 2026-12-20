#include <polyglot/schema/fields/containers.hpp>
#include <polyglot/schema/check/structure.hpp>
#include <polyglot/codec/binary_integer_le.hpp>

#include "checksum.hpp"

#include <cstdint>
#include <type_traits>

namespace size = polyglot::size;
using U8 = polyglot::codec::bin::IntegerLE<std::uint8_t>;

template<typename... Fields>
consteval bool valid_structure()
{
  polyglot::check::validate_structure(std::type_identity<polyglot::Frame<Fields...>>{});
  return true;
}

namespace empty_fields
{
  static_assert(valid_structure<polyglot::Field<1, polyglot::Enum<int, size::LongestMatch, polyglot::CaseByte<0>>>>());
}

namespace enum_policies
{
  using Fixed = polyglot::Field<7, polyglot::Enum<int, size::Fixed<2>, polyglot::CaseByte<1, 'A'>>>;
  using Dynamic = polyglot::Field<8, polyglot::Enum<int, size::Dynamic<1, U8>, polyglot::CaseByte<1, 'A'>>>;
  using Terminated = polyglot::Field<9, polyglot::Enum<int, size::Terminated<';'>, polyglot::CaseByte<1, 'A'>>>;
  using ToRegionEnd = polyglot::Field<10, polyglot::Enum<int, size::ToRegionEnd, polyglot::CaseByte<1, 'A'>>>;
  using Shortest = polyglot::Field<11, polyglot::Enum<int, size::ShortestMatch, polyglot::CaseByte<0>, polyglot::CaseByte<1, 'A'>>>;
  using Longest = polyglot::Field<12, polyglot::Enum<unsigned, size::LongestMatch, polyglot::CaseByte<0u, 'A'>, polyglot::CaseByte<1u, 'A', 'B'>>>;
  static_assert(valid_structure<polyglot::Field<5, polyglot::Bytes<size::Fixed<1>>>, polyglot::Field<6, polyglot::Value<std::uint8_t, size::Fixed<1>, U8>>, Fixed, Dynamic, Terminated, Shortest, Longest, ToRegionEnd, polyglot::Stop<'!'>>());
}

namespace enum_sequences
{
  using Padded = polyglot::Field<1, polyglot::Enum<int, size::Fixed<4>, polyglot::CaseByte<0>, polyglot::CaseByte<1, 'A'>, polyglot::CaseByte<2, 'A', 0, 'B'>>>;
  using Exact = polyglot::Field<1, polyglot::Enum<int, size::Terminated<';'>, polyglot::CaseByte<0, 'A'>, polyglot::CaseByte<1, 'A', 0>, polyglot::CaseByte<2>, polyglot::CaseByte<3, 0>>>;
  static_assert(valid_structure<Padded>());
  static_assert(valid_structure<Exact>());
}

namespace to_region_end_boundaries
{
  using Payload = polyglot::Field<1, polyglot::Bytes<size::ToRegionEnd>>;
  static_assert(valid_structure<polyglot::Length<1, 2, 1, U8>, Payload, polyglot::Field<2, polyglot::Value<std::uint8_t, size::Fixed<1>, U8>>>());
  static_assert(valid_structure<Payload, polyglot::Checksum<std::uint8_t, 1, 0, 0, U8, checksum8>, polyglot::Stop<'!'>>());
  static_assert(valid_structure<Payload, polyglot::Stop<'!'>, polyglot::Delimiter<'\n'>>());
  static_assert(valid_structure<Payload, polyglot::Delimiter<'\n'>>());
  // Length may follow ToRegionEnd when a marker supplies its boundary.
  static_assert(valid_structure<Payload, polyglot::Length<0, 0, 1, U8>, polyglot::Stop<'!'>>());
}
