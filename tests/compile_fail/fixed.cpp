#include <polyglot/schema/fields/containers.hpp>
#include <polyglot/schema/fields/framing.hpp>
#include <polyglot/schema/frame.hpp>

namespace size = polyglot::size;

#if defined(POLYGLOT_CASE_zero_fixed)
using Invalid = size::Fixed<0>;
#elif defined(POLYGLOT_CASE_zero_fixed_multiple)
using Invalid = polyglot::Frame<polyglot::Field<1, polyglot::Bytes<size::Fixed<0>>>, polyglot::Field<2, polyglot::Bytes<size::Fixed<0>>>>;
#elif defined(POLYGLOT_CASE_enum_zero_width_sequence)
using Invalid = polyglot::Frame<polyglot::Field<1, polyglot::Enum<int, size::Fixed<0>, polyglot::CaseByte<0, 0>>>, polyglot::Stop<'!'>>;
#else
#error Unknown fixed size test
#endif

static_assert(sizeof(Invalid) > 0);
