#pragma once

#include <cstdint>
#include <cstddef>
#include <type_traits>
#include <utility>
#include <span>
#include <expected>
#include <functional>
#include <tuple>

#include "error.hpp"

#include "schema/check/structure.hpp"
#include "schema/fields/containers.hpp"
#include "schema/fields/elements.hpp"
#include "schema/fields/framing.hpp"
#include "schema/frame.hpp"
#include "schema/traits/identity.hpp"

#include "writer/container.hpp"
#include "writer/output.hpp"


namespace polyglot
{
  // Gives the callback of a writer access to the frame.
  template<typename Frame>
  class frame_builder
  {
  public:
    explicit frame_builder(detail::output& output)
      : m_output{output}
    {

    }

    frame_builder(const frame_builder&) = delete;
    frame_builder& operator=(const frame_builder&) = delete;

    // Writes the whole frame. The arguments give every field once, in any order: set<Id>(value).
    template<typename... Given>
    void fill(Given&&... given)
    {
      detail::validate_given<Given...>(std::type_identity<Frame>{});

      m_output.start();
      [&]<std::size_t... I>(std::index_sequence<I...>) { (write<std::tuple_element_t<I, fields_type>>(given...), ...); }(std::make_index_sequence<field_count>{});
      m_output.finish();
    }

  private:
    using fields_type = typename Frame::fields_type;

    static constexpr std::size_t field_count = std::tuple_size_v<fields_type>;

  private:
    detail::output& m_output;

  private:
    template<typename Field, typename... Given>
    void write(Given&... given)
    {
      if constexpr (traits::is_field<Field>)
        detail::write_field(m_output, Field{}, given...);
      else
        m_output.write([](std::span<std::uint8_t> room) { return Field::encode(room); });
    }
  };

  template<typename Frame, typename Callback>
  class writer
  {
  public:
    explicit writer(Frame, Callback callback)
      : m_callback{std::move(callback)}
    {
      check::validate_structure(std::type_identity<Frame>{});
    }

    // One call writes one frame at the start of the output and returns its bytes.
    std::expected<std::span<const std::uint8_t>, err::id> process(std::span<std::uint8_t> output)
    {
      using builder_type = frame_builder<Frame>;
      static_assert(std::is_invocable_v<Callback&, builder_type&>, "writer: callback must accept the frame_builder: void(polyglot::frame_builder<Frame>&)");

      detail::output result{output};
      builder_type data{result};
      static_cast<void>(std::invoke(m_callback, data));

      return result.frame();
    }

  private:
    Callback m_callback;
  };
}
