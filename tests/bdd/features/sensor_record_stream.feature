Feature: A virtual file yields validated sensor records lazily
  A file handle feeds fixed-size chunks into a parser that yields complete records on demand.
  The parser retains only unconsumed bytes. Its limit counts live chunks, including a partial
  chunk carried over from the preceding record. A file rule decides whether headers and tails
  are optional or meaningful; its record builder continues across chunks. The field-only rule
  constructs directly from the segmented view; the retaining rule copies source text afterward.

  Scenario: A record split across chunks yields its fields without reading the whole file
    Given a virtual file with these parts
      | kind   | text                            |
      | record | [A]{id=7;reading=42}[A:7:42]*  |
      | record | [B]{id=9;reading=11}[B:9:11]*  |
    When its handle feeds chunks of size 6 with at most 16 blocks into a record parser
    Then no file bytes have been read
    When the next record is requested
    Then the record is A with id 7, reading 42
    And the record has no original text
    And the file has read 30 bytes
    When the next record is requested
    Then the record is B with id 9, reading 11
    And the file has read 58 bytes

  Scenario: A retaining rule copies source text only after constructing the record
    Given a virtual file with these parts
      | kind   | text                           |
      | record | [A]{id=7;reading=42}[A:7:42]* |
    And the record rule retains original text
    When its handle feeds chunks of size 5 with at most 16 blocks into a record parser
    And the next record is requested
    Then the record is A with id 7, reading 42
    And the record retains original text
      | text                          |
      | [A]{id=7;reading=42}[A:7:42]* |

  Scenario: The active block budget is reused after a completed record is discarded
    Given a virtual file with these parts
      | kind   | text                           |
      | record | [A]{id=7;reading=42}[A:7:42]* |
      | record | [B]{id=9;reading=11}[B:9:11]* |
    When its handle feeds chunks of size 7 with at most 5 blocks into a record parser
    And the next record is requested
    Then the record is A with id 7, reading 42
    And the file has read 35 bytes
    When the next record is requested
    Then the record is B with id 9, reading 11

  Scenario: A second record already in the retained tail needs no new file chunk
    Given a virtual file with these parts
      | kind   | text                           |
      | record | [A]{id=7;reading=42}[A:7:42]* |
      | record | [B]{id=9;reading=11}[B:9:11]* |
    When its handle feeds chunks of size 64 with at most 1 blocks into a record parser
    And the next record is requested
    Then the record is A with id 7, reading 42
    And the file has read 58 bytes
    When the next record is requested
    Then the record is B with id 9, reading 11
    And the file has read 58 bytes

  Scenario: A record larger than the active block budget is rejected
    Given a virtual file with these parts
      | kind   | text                           |
      | record | [A]{id=7;reading=42}[A:7:42]* |
    When its handle feeds chunks of size 7 with at most 4 blocks into a record parser
    And the next record is requested
    Then the record is rejected as length
    And the file has read 28 bytes

  Scenario: A short retained tail can exhaust the block budget before a record reaches the byte limit
    Given a virtual file with these parts
      | kind   | text                           |
      | record | [A]{id=7;reading=42}[A:7:42]* |
      | record | [B]{id=9;reading=11}[B:9:11]* |
    When its handle feeds chunks of size 30 with at most 1 blocks into a record parser
    And the next record is requested
    Then the record is A with id 7, reading 42
    And the file has read 30 bytes
    When the next record is requested
    Then the record is rejected as length
    And the file has read 30 bytes

  Scenario Outline: The declared payload fits after a partial block within the live-block budget
    Given a virtual file with these sensor records
      | source | id | reading | payload_char | repetitions | record_bytes |
      | A      | 7  | 42      | none         | 0           | 29           |
      | B      | 9  | 11      | <char>       | <repeat>    | <bytes>      |
    When its handle feeds chunks of size <chunk_size> with at most <max_blocks> blocks into a record parser
    And the next record is requested
    Then the record is A with id 7, reading 42
    And the file has read <first_read> bytes
    When the next record is requested
    Then a validated record of <bytes> bytes is yielded
    And the payload matches these declared contents
      | character | repetitions |
      | <char>    | <repeat>    |
    And the complete file has been read
    When the next record is requested
    Then the record parser is exhausted

    Examples:
      | char | repeat | bytes | chunk_size | max_blocks | first_read |
      | x    | 498    | 540   | 60         | 10         | 60         |

  Scenario Outline: The declared payload exceeds the live-block budget after a partial block
    Given a virtual file with these sensor records
      | source | id | reading | payload_char | repetitions | record_bytes |
      | A      | 7  | 42      | none         | 0           | 29           |
      | B      | 9  | 11      | <char>       | <repeat>    | <bytes>      |
    When its handle feeds chunks of size <chunk_size> with at most <max_blocks> blocks into a record parser
    And the next record is requested
    Then the record is A with id 7, reading 42
    When the next record is requested
    Then the record is rejected as length
    And the file has read <read_before_rejection> bytes

    Examples:
      | char | repeat | bytes | chunk_size | max_blocks | read_before_rejection |
      | x    | 538    | 580   | 60         | 10         | 600                   |

  Scenario Outline: A short final chunk completes a record without a file tail marker
    Given a virtual file with these sensor records
      | source | id | reading | payload_char | repetitions | record_bytes |
      | A      | 7  | 42      | <char>       | <repeat>    | <bytes>      |
    When its handle feeds chunks of size <chunk_size> with at most <max_blocks> blocks into a record parser
    And the next record is requested
    Then a validated record of <bytes> bytes is yielded
    And the payload matches these declared contents
      | character | repetitions |
      | <char>    | <repeat>    |
    And the complete file has been read
    When the next record is requested
    Then the record parser is exhausted

    Examples:
      | char | repeat | bytes | chunk_size | max_blocks |
      | x    | 131    | 173   | 60         | 10         |

  Scenario: A discardable file header is skipped before the first record
    Given a virtual file with these parts
      | kind   | text                           |
      | header | records-v1                     |
      | record | [A]{id=7;reading=42}[A:7:42]* |
    When its handle feeds chunks of size 4 with at most 16 blocks into a record parser
    And the next record is requested
    Then the record is A with id 7, reading 42

  Scenario: A meaningful file header constrains the source of produced records
    Given a virtual file with these parts
      | kind   | text                           |
      | header | source=A                       |
      | record | [A]{id=7;reading=42}[A:7:42]* |
    And the file rule requires a source header
    When its handle feeds chunks of size 5 with at most 16 blocks into a record parser
    And the next record is requested
    Then the record is A with id 7, reading 42
    When the next record is requested
    Then the record parser is exhausted

  Scenario: A record conflicting with its meaningful file header is rejected
    Given a virtual file with these parts
      | kind   | text                           |
      | header | source=A                       |
      | record | [B]{id=7;reading=42}[B:7:42]* |
    And the file rule requires a source header
    When its handle feeds chunks of size 5 with at most 16 blocks into a record parser
    And the next record is requested
    Then the record is rejected as verification

  Scenario: Comments between records are skipped without losing the next object
    Given a virtual file with these parts
      | kind    | text                           |
      | comment | before                         |
      | record  | [A]{id=7;reading=42}[A:7:42]* |
      | comment | after                          |
      | record  | [B]{id=9;reading=11}[B:9:11]* |
    When its handle feeds chunks of size 5 with at most 16 blocks into a record parser
    And the next record is requested
    Then the record is A with id 7, reading 42
    When the next record is requested
    Then the record is B with id 9, reading 11

  Scenario: A completed record with mismatched head and tail is rejected after construction
    Given a virtual file with these parts
      | kind   | text                           |
      | record | [A]{id=7;reading=42}[B:7:42]* |
    When its handle feeds chunks of size 3 with at most 16 blocks into a record parser
    And the next record is requested
    Then the record is rejected as verification

  Scenario: A completed record whose tail disagrees with a data feature is rejected
    Given a virtual file with these parts
      | kind   | text                           |
      | record | [A]{id=7;reading=42}[A:7:99]* |
    When its handle feeds chunks of size 3 with at most 16 blocks into a record parser
    And the next record is requested
    Then the record is rejected as verification

  Scenario: A completed record whose tail misstates its payload length is rejected
    Given a virtual file with these parts
      | kind   | text                                        |
      | record | [A]{id=7;reading=42;payload=xx}[A:7:42:3]* |
    When its handle feeds chunks of size 60 with at most 16 blocks into a record parser
    And the next record is requested
    Then the record is rejected as verification

  Scenario: A completed record with missing structured data cannot be constructed
    Given a virtual file with these parts
      | kind   | text                  |
      | record | [A]{id=7}[A:7:42]*   |
    When its handle feeds chunks of size 3 with at most 16 blocks into a record parser
    And the next record is requested
    Then the record is rejected as structure

  Scenario: EOF with an incomplete final record is an error
    Given a virtual file with these parts
      | kind   | text                          |
      | record | [A]{id=7;reading=42}[A:7:42] |
    When its handle feeds chunks of size 4 with at most 7 blocks into a record parser
    And the next record is requested
    Then the record is rejected as incomplete

  Scenario Outline: EOF inside a declared string field is an error
    Given a virtual file ending with this unclosed sensor record
      | source | id | reading | payload_char | repetitions | record_bytes |
      | A      | 7  | 42      | <char>       | <repeat>    | <bytes>      |
    When its handle feeds chunks of size <chunk_size> with at most <max_blocks> blocks into a record parser
    And the next record is requested
    Then the record is rejected as incomplete
    And the complete file has been read

    Examples:
      | char | repeat | bytes | chunk_size | max_blocks |
      | x    | 131    | 159   | 60         | 10         |

  Scenario: A discardable file tail ends the record generator normally
    Given a virtual file with these parts
      | kind   | text                           |
      | record | [A]{id=7;reading=42}[A:7:42]* |
      | footer | done                           |
    When its handle feeds chunks of size 4 with at most 16 blocks into a record parser
    And the next record is requested
    Then the record is A with id 7, reading 42
    And the file has read 32 bytes
    And the record parser remains active
    When the next record is requested
    Then the record parser is exhausted
    And the file has read 35 bytes

  Scenario: A rule can require a completion tail after the last record
    Given a virtual file with these parts
      | kind   | text                           |
      | record | [A]{id=7;reading=42}[A:7:42]* |
      | footer | done                           |
    And the file rule requires a completion tail
    When its handle feeds chunks of size 5 with at most 16 blocks into a record parser
    And the next record is requested
    Then the record is A with id 7, reading 42
    When the next record is requested
    Then the record parser is exhausted

  Scenario: Missing a required completion tail is an error
    Given a virtual file with these parts
      | kind   | text                           |
      | record | [A]{id=7;reading=42}[A:7:42]* |
    And the file rule requires a completion tail
    When its handle feeds chunks of size 5 with at most 16 blocks into a record parser
    And the next record is requested
    Then the record is A with id 7, reading 42
    When the next record is requested
    Then the record is rejected as missing-footer

  Scenario: An empty virtual file has no records
    Given an empty virtual file
    When its handle feeds chunks of size 4 with at most 16 blocks into a record parser
    Then no file bytes have been read
    When the next record is requested
    Then the record parser is exhausted

  Scenario: Zero chunk size is rejected before the file is read
    Given an empty virtual file
    When its handle feeds chunks of size 0 with at most 16 blocks into a record parser
    Then the chunk size is rejected
    And no file bytes have been read
