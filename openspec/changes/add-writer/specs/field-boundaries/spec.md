# Spec Delta

## ADDED Requirements

### Requirement: Widths that the schema fixes
An element MUST NOT have the size `to_region_end` where the schema fixes its width: in a slot of `split::fixed<N>`, as the rest that fixed siblings leave of a known content, or as the sole element of a known content under `split::implicit`. It SHALL state this width with `size::fixed` instead. The end of a `to_region_end` element is therefore always found while parsing.

#### Scenario: Open-ended element in a slot
- **WHEN** a slot of `split::fixed<4>` holds an element with the size `to_region_end`
- **THEN** the schema is rejected at compile time

#### Scenario: Open-ended rest of a known content
- **WHEN** an implicit tuple with the size `fixed<6>` holds a `to_region_end` member between two one-byte members
- **THEN** the schema is rejected at compile time

#### Scenario: Open-ended sole element of a known content
- **WHEN** an implicit list with `MaxNum` 1 and the size `fixed<4>` holds a `to_region_end` element
- **THEN** the schema is rejected at compile time

#### Scenario: [compile-check] Width stated by the element
- **WHEN** the same three elements have the sizes `fixed<4>`
- **THEN** the schemas are valid

## MODIFIED Requirements

### Requirement: to_region_end in slots
Any number of siblings SHALL be allowed to use `to_region_end` under `split::delimited`, because the next separator ends each of them. The interior of an enclosed element has an end of its own as well.

#### Scenario: Several open-ended members
- **GIVEN** a comma-delimited tuple with three `to_region_end` members and a newline terminator
- **WHEN** the parser receives `12,34,56\n`
- **THEN** the members hold `12`, `34`, and `56`
