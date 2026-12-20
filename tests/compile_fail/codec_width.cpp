#include <cstdint>
#include <span>

#include <polyglot/codec/binary_float_le.hpp>
#include <polyglot/codec/binary_integer_le.hpp>
#include <polyglot/schema/fields/containers.hpp>
#include <polyglot/schema/fields/framing.hpp>

using U8 = polyglot::codec::bin::IntegerLE<std::uint8_t>;
using F32 = polyglot::codec::bin::FloatLE<float>;

std::uint8_t checksum(std::span<const std::uint8_t>);

#if defined(POLYGLOT_CASE_width_dynamic)
using Invalid = polyglot::size::Dynamic<2, U8>;
#elif defined(POLYGLOT_CASE_width_length)
using Invalid = polyglot::Length<0, 0, 2, U8>;
#elif defined(POLYGLOT_CASE_width_checksum)
using Invalid = polyglot::Checksum<std::uint8_t, 2, 0, 0, U8, checksum>;
#elif defined(POLYGLOT_CASE_width_value)
using Invalid = polyglot::Value<float, polyglot::size::Fixed<3>, F32>;
#else
#error Unknown codec width test
#endif

static_assert(sizeof(Invalid) > 0);
