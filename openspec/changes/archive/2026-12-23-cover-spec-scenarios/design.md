# Design

## Context

See `proposal.md` for the motivation. The behavior already exists, so a new test cannot fail first.

## Goals / Non-Goals

**Goals:** every scenario listed below has a permanent test, and each runtime test is shown to detect a fault.

**Non-Goals:** changing behavior or restructuring the existing tests.

## Decisions

- **Prove each runtime test with a temporary fault instead of a Red step.** In a copy of the library, the rule that the test protects is broken, and the test must fail. This replaces the failing test that new behavior would have.
- **Extend the existing test files.** Each test stands next to the tests of the same policy. The marker scenario becomes a section of the test that already uses the same frame.
- **The unreachable width is a static assertion.** It records a known limit of the known-width check. If that check becomes stricter, the assertion and its scenario change together.

| Scenario | Test |
| :--- | :--- |
| Match across a join | `parser_bytes.cpp`: ends a terminated field at a match across its join |
| Marker byte inside the payload | `parser_partial.cpp`: section on the first marker occurrence |
| Unreachable width inside the range | `schema_structure.cpp`: `delimited_split::Unreachable` |
| Prefixed child in a slot; Separator inside prefixed content | `parser_delimited.cpp`: splits before a child reads its own prefix |
| Only a separator | `parser_delimited.cpp`: counts a lone separator as two omitted positions |
| Error in a partial container | `parser_list.cpp`: reports element errors only after its content arrives |
| Marker inside an unquoted element | `parser_quoted.cpp`: treats a marker inside an unquoted element as content |
| Escape equal to the marker | `parser_quoted.cpp`: accepts an escape equal to its marker |
| Another quote inside an enclosure | `parser_quoted.cpp`: ignores other quotes inside an enclosure |
| Doubled escape before a marker | `parser_quoted.cpp`: has no escape for the escape |
| Markers in the size prefix | `parser_quoted.cpp`: counts markers in the size prefix |

## Proposed Test Code

```diff
--- a/tests/parser_bytes.cpp
+++ b/tests/parser_bytes.cpp
@@ -80,3 +80,20 @@ TEST_CASE("parser uses the first local terminator and consumes a separate frame
   CHECK(parser.process(input) == 3);
   CHECK(calls == 1);
 }
+
+TEST_CASE("parser ends a terminated field at a match across its join")
+{
+  using Frame = polyglot::Frame<polyglot::Field<1, polyglot::Bytes<size::Terminated<'a', 'b', 'a'>>>>;
+  std::size_t calls = 0;
+  polyglot::Parser parser{Frame{{}}, [&](const polyglot::FrameData<Frame>& data)
+  {
+    ++calls;
+    REQUIRE(data.get<1>().has_value());
+    CHECK(data.get<1>()->empty());
+  }};
+
+  // The value "ab" and its terminator form an earlier terminator at offset zero.
+  const std::array<std::uint8_t, 5> input{'a', 'b', 'a', 'b', 'a'};
+  CHECK(parser.process(input) == 3);
+  CHECK(calls == 1);
+}
--- a/tests/parser_delimited.cpp
+++ b/tests/parser_delimited.cpp
@@ -2,6 +2,7 @@
 #include <catch2/catch_test_macros.hpp>
 
 #include <polyglot/parser.hpp>
+#include <polyglot/codec/binary_integer_le.hpp>
 
 #include "ascii.hpp"
 
@@ -187,3 +188,45 @@ TEST_CASE("parser Delimited tuple with one position rejects empty content")
   CHECK(parser.process(ascii_bytes("12\n")) == 3);
   CHECK(parser.process(ascii_bytes("\n")) == std::unexpected(polyglot::err::ID::ContainerInvalidCount));
 }
+
+TEST_CASE("parser Delimited splits before a child reads its own prefix")
+{
+  using U8 = polyglot::codec::bin::IntegerLE<std::uint8_t>;
+  using Items = polyglot::List<polyglot::Bytes<size::Dynamic<1, U8>>, 0, 4, size::Terminated<'\n'>, split::Delimited<','>>;
+  using Frame = polyglot::Frame<polyglot::Field<10, Items>>;
+
+  std::size_t calls = 0;
+  polyglot::Parser parser{Frame{{}}, [&](const polyglot::FrameData<Frame>& data)
+  {
+    ++calls;
+    REQUIRE(data.get<10>().size() == 1);
+    CHECK(ascii_text(*data.get<10>()[0]).compare("AB") == 0);
+  }};
+
+  CHECK(parser.process(ascii_bytes("\x02" "AB\n")) == 4);
+  CHECK(calls == 1);
+
+  // The prefix covers one byte, so the slot keeps an unused one.
+  CHECK(parser.process(ascii_bytes("\x01" "AB\n")) == std::unexpected(polyglot::err::ID::FieldInvalidSize));
+  // The prefix covers the comma, but the comma still ends the slot.
+  CHECK(parser.process(ascii_bytes("\x03" "A,B\n")) == std::unexpected(polyglot::err::ID::FieldInvalidSize));
+  CHECK(calls == 1);
+}
+
+TEST_CASE("parser Delimited counts a lone separator as two omitted positions")
+{
+  using Items = polyglot::List<Rest, 0, 4, size::Terminated<'\n'>, split::Delimited<','>>;
+  using Frame = polyglot::Frame<polyglot::Field<10, Items>>;
+
+  std::size_t calls = 0;
+  polyglot::Parser parser{Frame{{}}, [&](const polyglot::FrameData<Frame>& data)
+  {
+    ++calls;
+    REQUIRE(data.get<10>().size() == 2);
+    CHECK_FALSE(data.get<10>()[0].has_value());
+    CHECK_FALSE(data.get<10>()[1].has_value());
+  }};
+
+  CHECK(parser.process(ascii_bytes(",\n")) == 2);
+  CHECK(calls == 1);
+}
--- a/tests/parser_list.cpp
+++ b/tests/parser_list.cpp
@@ -152,3 +152,15 @@ TEST_CASE("parser List repeats a ToRegionEnd element only once")
   CHECK(count == 0);
   CHECK(calls == 2);
 }
+
+TEST_CASE("parser List reports element errors only after its content arrives")
+{
+  using Items = polyglot::Field<10, polyglot::List<polyglot::Enum<int, size::Fixed<1>, polyglot::CaseByte<1, 'A'>>, 0, 4, size::Dynamic<1, U8>, split::Implicit>>;
+  using Frame = polyglot::Frame<Items>;
+  polyglot::Parser parser{Frame{{}}, [](const auto&) { FAIL("an invalid element must not deliver a frame"); }};
+
+  // The first element is already invalid, but the list still waits for its second byte.
+  const std::array<std::uint8_t, 3> input{2, 'X', 'A'};
+  CHECK(parser.process(std::span{input}.first(2)) == std::unexpected(polyglot::err::ID::FrameNotReady));
+  CHECK(parser.process(input) == std::unexpected(polyglot::err::ID::FieldInvalidEnum));
+}
--- a/tests/parser_partial.cpp
+++ b/tests/parser_partial.cpp
@@ -140,6 +140,15 @@ TEST_CASE("parser resolves ToRegionEnd before fixed suffix fields and a delimite
     CHECK(parser.process(input) == input.size());
     CHECK(calls == 1);
   }
+  SECTION("the first marker occurrence ends the region without backtracking")
+  {
+    // The payload contains the stop byte, so the byte after it is checked as the delimiter.
+    const std::array<std::uint8_t, 6> marker_in_payload{0x41, 0x03, 0x42, 0x55, 0x03, 0x0A};
+    CHECK(parser.process(marker_in_payload) == std::unexpected(polyglot::err::ID::FieldInvalidDelimiter));
+    CHECK(calls == 0);
+    CHECK(parser.process(input) == input.size());
+    CHECK(calls == 1);
+  }
   SECTION("boundary before the fixed suffix cannot define a valid length")
   {
     const std::array<std::uint8_t, 2> invalid{0x03, 0x0A};
--- a/tests/parser_quoted.cpp
+++ b/tests/parser_quoted.cpp
@@ -231,3 +231,81 @@ TEST_CASE("parser Quoted fixed slots bound their enclosures")
   CHECK(parser.process(ascii_bytes("\x07\"ab\"\"c\"")) == std::unexpected(polyglot::err::ID::FieldInvalidSize));
   CHECK(calls == 1);
 }
+
+TEST_CASE("parser Quoted treats a marker inside an unquoted element as content")
+{
+  using Items = polyglot::List<Rest, 0, 4, size::Terminated<'\n'>, Csv>;
+  using Frame = polyglot::Frame<polyglot::Field<10, Items>>;
+
+  std::size_t calls = 0;
+  polyglot::Parser parser{Frame{{}}, [&](const polyglot::FrameData<Frame>& data)
+  {
+    ++calls;
+    REQUIRE(data.get<10>().size() == 2);
+    CHECK(ascii_text(*data.get<10>()[0]).compare("a\"b") == 0);
+    CHECK(ascii_text(*data.get<10>()[1]).compare("c") == 0);
+  }};
+  CHECK(parser.process(ascii_bytes("a\"b,c\n")) == 6);
+  CHECK(calls == 1);
+}
+
+TEST_CASE("parser Quoted accepts an escape equal to its marker")
+{
+  using Doubled = split::Quote<split::Sequence<'"'>, split::Sequence<'"'>>;
+  using Items = polyglot::List<Rest, 0, 4, size::Terminated<'\n'>, split::Quoted<split::Delimited<','>, Doubled>>;
+  using Frame = polyglot::Frame<polyglot::Field<10, Items>>;
+
+  std::size_t calls = 0;
+  polyglot::Parser parser{Frame{{}}, [&](const polyglot::FrameData<Frame>& data)
+  {
+    ++calls;
+    REQUIRE(data.get<10>().size() == 1);
+    CHECK(ascii_text(*data.get<10>()[0]).compare("a\"\"b") == 0);
+  }};
+  CHECK(parser.process(ascii_bytes("\"a\"\"b\"\n")) == 7);
+  CHECK(calls == 1);
+}
+
+TEST_CASE("parser Quoted ignores other quotes inside an enclosure")
+{
+  using SingleQuote = split::Quote<split::Sequence<'\''>>;
+  using Items = polyglot::List<Rest, 0, 4, size::Terminated<'\n'>, split::Quoted<split::Delimited<','>, DoubleQuote, SingleQuote>>;
+  using Frame = polyglot::Frame<polyglot::Field<10, Items>>;
+
+  std::size_t calls = 0;
+  polyglot::Parser parser{Frame{{}}, [&](const polyglot::FrameData<Frame>& data)
+  {
+    ++calls;
+    REQUIRE(data.get<10>().size() == 2);
+    CHECK(ascii_text(*data.get<10>()[0]).compare("a',b") == 0);
+    CHECK(ascii_text(*data.get<10>()[1]).compare("c") == 0);
+  }};
+  CHECK(parser.process(ascii_bytes("\"a',b\",c\n")) == 9);
+  CHECK(calls == 1);
+}
+
+TEST_CASE("parser Quoted has no escape for the escape")
+{
+  using Items = polyglot::List<Rest, 0, 4, size::Terminated<'\n'>, Csv>;
+  using Frame = polyglot::Frame<polyglot::Field<10, Items>>;
+  polyglot::Parser parser{Frame{{}}, [](const auto&) { FAIL("an unclosed enclosure must not deliver a frame"); }};
+
+  // The second backslash still escapes the marker, so nothing closes the enclosure.
+  CHECK(parser.process(ascii_bytes("\"a\\\\\"\n")) == std::unexpected(polyglot::err::ID::FieldInvalidQuote));
+}
+
+TEST_CASE("parser Quoted counts markers in the size prefix")
+{
+  using Items = polyglot::List<Rest, 0, 4, size::Dynamic<1, U8>, Csv>;
+  using Frame = polyglot::Frame<polyglot::Field<10, Items>>;
+
+  std::size_t calls = 0;
+  polyglot::Parser parser{Frame{{}}, [&](const polyglot::FrameData<Frame>& data)
+  {
+    ++calls;
+    REQUIRE(data.get<10>().size() == 1);
+    CHECK(ascii_text(*data.get<10>()[0]).compare("abc") == 0);
+  }};
+  CHECK(parser.process(ascii_bytes("\x05\"abc\"")) == 6);
+  CHECK(calls == 1);
+}
--- a/tests/schema_structure.cpp
+++ b/tests/schema_structure.cpp
@@ -158,6 +158,8 @@ namespace delimited_split
   using Omitted = Tuple<size::Fixed<1>, split::Delimited<','>, Field<1, Bytes<size::Fixed<8>>>, Field<2, Bytes<size::Fixed<8>>>>;
   using OmittedList = List<Bytes<size::Fixed<8>>, 2, 4, size::Fixed<1>, split::Delimited<','>>;
   using Empty = List<Rest, 0, 4, size::Fixed<1>, split::Delimited<','>>;
+  // Three bytes lie between the smallest and largest content, although only 1, 5, and 9 can occur.
+  using Unreachable = Tuple<size::Fixed<3>, split::Delimited<','>, Field<1, Bytes<size::Fixed<4>>>, Field<2, Bytes<size::Fixed<4>>>>;
 
   static_assert(valid_element<Fields>());
   static_assert(valid_structure<Length<1, 1, 1, U8>, Field<1, Items>>());
@@ -165,6 +167,7 @@ namespace delimited_split
   static_assert(valid_element<Omitted>());
   static_assert(valid_element<OmittedList>());
   static_assert(valid_element<Empty>());
+  static_assert(valid_element<Unreachable>());
 }
 
 namespace enclosure
```

## Risks / Trade-offs

- No resource or performance impact on the library: only the test executable grows.
