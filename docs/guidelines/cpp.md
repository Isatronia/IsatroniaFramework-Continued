# C++ coding style

English | [中文](cpp.zh.md)

Use C++20 and Hungarian notation under the following rules.

## Functions and variables

Use UpperCamelCase for free functions and lowerCamelCase for methods. Omit function prefixes. Separate function definitions with a blank line.

Use lowerCamelCase for variables. Prefix globals with `g_` and class members with `m`. For private members use a leading underscore instead, as in `_mVelocity`. Members of methodless classes and conventional short names in physics or mathematics such as `x` and `y` are exempt from the member prefix. Prefer a `struct` for data without methods.

Use a leading underscore and uppercase letters for temporary parameters in functions that perform simple calculations or assignments or have fewer than 15 lines. Use this form also for temporary variables in range-based loops. Reserve it for these cases. Keep the name short, usually one word or a few letters, as in `_E` or `_TEMP_VARIABLE`.

## Types and expressions

Declare integers with an explicit width such as `__int64`, except where an API requires another type such as `size_t` in Windows code.

Do not use `auto` for variable definitions except for the following cases.

- Lambda expressions.
- Type names longer than 20 letters.
- Structured bindings such as `auto [key, value] = map;`.
- Range-based loops with an obvious element type, such as `for (auto img : imageList)`.

Prefer constants on the left in comparisons, as in `if (NULL == var)`.

## Classes and namespaces

Use unprefixed class names by default. Prefix framework classes with the project identifier, as in `IFPhysics`, `IFMemory` and `IFRect`. Prefix interfaces (abstract classes with pure virtual functions) with `I`.

Declare methods before data members in separate regions. Write each applicable access specifier explicitly, including `public:`, `private:` and `protected:`. Omit empty sections.

Use namespaces to identify modules. Never use `using namespace`.

## Macros

Prefix local macros with `__`, as in `__INF__`. Keep their use within the defining file. Global definitions and mathematical constants such as `__PI__` and `__THREADS_LIMIT__` may span files.

## Common prefixes

| Prefix | Meaning |
| --- | --- |
| `a` | Array |
| `b` | BOOL (int) |
| `c` | Character |
| `cb` | Byte count |
| `cr` | Color reference value |
| `cx` | Count along x (short) |
| `dw` | DWORD (unsigned long) |
| `f` | Flags, usually multiple bits |
| `g_` | Global |
| `h` | Handle |
| `i` | Integer |
| `l` | Long |
| `lp` | Long pointer |
| `n` | Short integer |
| `p` | Pointer |
| `s` | String |
| `sz` | Zero-terminated string |
| `tm` | Text metric |
| `u` | Unsigned integer |
| `ul` | Unsigned long (ULONG) |
| `w` | WORD (unsigned short) |
| `x`, `y` | Coordinates (short) |
