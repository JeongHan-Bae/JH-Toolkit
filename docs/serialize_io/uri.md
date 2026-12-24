# 🍯 **JH-Toolkit — `jh::serio::uri` API Reference**

📁 **Header:** `<jh/serialize_io/uri.h>`  
📦 **Namespace:** `jh::serio::uri`  
📅 **Version:** **1.4.1+** (2025)  
👤 **Author:** JeongHan-Bae `<mastropseudo@gmail.com>`

<div align="right">

[![Back to README](https://img.shields.io/badge/%20Back%20to%20README-blue?style=flat-square)](../../README.md)
[![Back to Module](https://img.shields.io/badge/%20Back%20to%20Module-green?style=flat-square)](overview.md)

</div>

---

## 🧭 Introduction

`jh::serio::uri` provides the **URI percent-encoding and decoding layer**
of the JH-Toolkit — an implementation of **RFC 3986 percent-encoding**
for byte sequences and UTF-8 text in URI/URL components.

The module offers two API tiers:

* **Byte APIs** — encode arbitrary bytes and decode with percent-syntax validation.
* **Text APIs** — also require valid UTF-8 without control characters.

Choose the API according to whether the value is bytes or text.

## Quick Start

```cpp
#include <jh/serio>

#include <iostream>
#include <string>

int main() {
    const std::string bytes{"A\0B", 3};
    const auto encoded_bytes = jh::serio::uri::encode(bytes);
    const auto decoded_bytes = jh::serio::uri::decode(encoded_bytes);

    const auto encoded_text = jh::serio::uri::encode_text("Hello world");
    const auto decoded_text = jh::serio::uri::decode_text(encoded_text);
    std::cout << encoded_bytes << ' ' << decoded_bytes.size()
              << ' ' << decoded_text << '\n';
}
```

Use the byte APIs when the value may contain arbitrary bytes. Use the text APIs when valid UTF-8 without control characters is part of the value's contract.

The same API is available through the header-only target or the optional
precompiled static target. Both forms are cross-platform and throw standard
exceptions for malformed data. See the
[dual-mode header guide](../macros/dual_mode_headers.md) for delivery details.

---

## 🌍 Overview

| Property            | Description                                             |
|---------------------|---------------------------------------------------------|
| **Module**          | Serialization I/O (`jh::serio`)                         |
| **Purpose**         | Encode and decode URI components using percent-encoding |
| **Specification**   | RFC 3986                                                |
| **Encoding format** | `%XX` hexadecimal byte representation                   |
| **Text validation** | Available through `encode_text` and `decode_text`       |
| **Binary support**  | Byte APIs preserve arbitrary byte sequences             |
| **Integration**     | Uses `jh::pod::string_view` validation utilities        |

---

## 🔹 Core API

| Function                        | Description                                         |
|---------------------------------|-----------------------------------------------------|
| `encode(std::string_view)`      | Percent-encode arbitrary bytes.                     |
| `decode(std::string_view)`      | Decode with percent-syntax validation.              |
| `encode_text(std::string_view)` | Encode after verifying UTF-8 text legality.         |
| `decode_text(std::string_view)` | Decode and validate the resulting UTF-8 text.       |

---

## ✳️ Percent Encoding (`encode`)

### `encode()`

```cpp
[[nodiscard]] std::string encode(
    const std::string_view& input
);
```

Encodes a string into **URI percent-encoded form**.

Characters outside the **unreserved set defined by RFC 3986** are converted
into the `%XX` hexadecimal representation.

Example:

```cpp
auto encoded = jh::serio::uri::encode("hello world");
// "hello%20world"
```

### Behavior

* Unreserved characters remain unchanged.
* Reserved or unsafe characters are encoded as `%XX`.
* No UTF-8 or legality checks are performed.

### Notes

* Accepts arbitrary byte sequences, including non-UTF-8 data.

---

## ✳️ Percent Decoding (`decode`)

### `decode()`

```cpp
[[nodiscard]] std::string decode(
    const std::string_view& input
);
```

Decodes percent-encoded URI text back into its original byte sequence.

Example:

```cpp
auto decoded = jh::serio::uri::decode("hello%20world");
// "hello world"
```

### Validation

The function verifies:

* Proper `%XX` structure
* Valid hexadecimal digits
* Correct sequence boundaries
* Raw unescaped bytes are RFC 3986 unreserved or reserved ASCII characters
* Raw spaces, control characters, and non-ASCII bytes are rejected; percent-encoded bytes remain byte-preserving

Escaped bytes may decode to arbitrary data, including control bytes and invalid UTF-8.

### Throws

| Exception            | Condition                                 |
|----------------------|-------------------------------------------|
| `std::runtime_error` | Input contains malformed percent-encoding or a forbidden unescaped byte |

---

## 🔐 Text API Variants

The text variants enforce **textual legality guarantees**.

They validate that the processed data:

* Is **valid UTF-8**
* Contains **no control characters**

These checks use the utility methods from `jh::pod::string_view`.

---

### `encode_text()`

```cpp
[[nodiscard]] std::string encode_text(
    const std::string_view& input
);
```

Encodes a string into percent-encoded form **after validating its legality**.

### Validation Rules

The input must satisfy:

* Valid UTF-8 sequence
* No control characters

### Throws

| Exception            | Condition                                               |
|----------------------|---------------------------------------------------------|
| `std::runtime_error` | Input is not valid UTF-8 or contains control characters |

### Recommended Use

Use this variant when these values are required to be text:

* HTTP query parameters
* URL path segments
* Web form input
* Any input whose contract requires UTF-8 text

---

### `decode_text()`

```cpp
[[nodiscard]] std::string decode_text(
    const std::string_view& input
);
```

Decodes percent-encoded text and validates the resulting string.

### Validation Rules

After decoding, the output must satisfy:

* Valid UTF-8 sequence
* No control characters

### Throws

| Exception            | Condition                                                        |
|----------------------|------------------------------------------------------------------|
| `std::runtime_error` | Malformed percent-encoding                                       |
| `std::runtime_error` | Decoded output is not valid UTF-8 or contains control characters |

### Recommended Use

Use this function when the decoded value must be text, such as:

* URLs from browsers
* HTTP query strings
* External API inputs
* Any source whose decoded value must be UTF-8 text

---

## 🧠 Design Notes

### Byte and Text Model

The API separates **encoding mechanics** from **semantic validation**:

| Layer     | Purpose                               |
|-----------|---------------------------------------|
| Byte API | Preserves arbitrary bytes             |
| Text API | Requires valid UTF-8 text             |

The distinction is the data contract, rather than whether the source is trusted.

---

### UTF-8 Legality Checking

The text validation layer relies on:

```cpp
jh::pod::string_view::is_legal()
```

This check ensures:

* Proper UTF-8 byte sequences
* Absence of ASCII control characters

This validation cost is approximately equivalent to **a single linear
scan of the string**.

---

### Internal Implementation

The high-level API is built on optimized primitives located in:

```cpp
jh::detail::uri_common
```

These provide:

* fast percent-encoding loops
* precomputed character classification
* minimal branching during encoding/decoding

---

## 🔄 URI Percent Encoding vs Base64

Although both modules exist under `jh::serio`, they solve different problems.

| Aspect        | URI Encoding        | Base64                  |
|---------------|---------------------|-------------------------|
| Category      | Text escaping       | Binary-to-text encoding |
| Output format | `%XX` escapes       | Base64 alphabet         |
| Data model    | Bytes or text       | Binary data             |
| Typical usage | URLs, query strings | binary transport        |

### Recommendation

For binary payloads, both encodings can be used according to the transport format. Base64 is available through:

```cpp
jh::serio::base64
jh::serio::base64url
```

Percent-encoding preserves arbitrary bytes when they must appear in a URI component.

---

## 🧩 Summary

`jh::serio::uri` provides percent encoding for byte data and validated text
in URI and URL components.

Its API design allows developers to choose between:

* **Byte-preserving encoding**
* **UTF-8 text validation**

| API             | Validation                   | Typical Usage     |
|-----------------|------------------------------|-------------------|
| `encode()`      | ✘ None                       | Arbitrary bytes   |
| `decode()`      | ✔ Percent syntax             | Arbitrary bytes   |
| `encode_text()` | ✔ UTF-8 + control char check | Text input        |
| `decode_text()` | ✔ Percent syntax + UTF-8     | Encoded text      |

The module integrates seamlessly with the JH-Toolkit serialization
ecosystem and complements binary codecs such as
`jh::serio::base64` and `jh::serio::base64url`.
