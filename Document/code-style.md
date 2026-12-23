# Project coding style

## C++

Use C++ 20 standard.

- Use **Hungarian Notation** with these constraints:
  - **Functions and methods**
    - No leading letter to note it's a function
    - Function name uses UpperCamelCase
    - Method name use lowerCamelCase
    - Void line between function defination
  - **Variables**
    - Variable name uses lowerCamelCase
    - Use leading `_` and all capitalized letters to notion a temp parameter (only for parameters of a function with simple math calculate or assignment, or a function less than 15 lines) or a temp variable used in ranged `for` loop, e.g. `_E`, `_TEMP_VARIABLE`. Usually, these name contains only one word or few letters
    - Use `g_` for global variables
    - Use `m` for class member variables to note it's a member instead a method; Exemptions:
      - Class that have no method (Prefer use `struct` instead)
      - Class that contains physics or math common short name, e.g. `x`, `y`
    - For private members, use `_` instead, e.g. `_mVielocity`
    - Always define integer variables with explicit length, e.g. `__int64 var`; Exemptions:
      - API that needs other typenames, e.g. Win API uses `size_t`
  - **Class**
    - No leading for class; Exemptions:
      - Framework defined classes always with project leading header to avoid ambiguous problem, e.g. `IFPhysics`, `IFMemory`, `IFRect`
      - Interfaces always leading with `I` (abstract class with pure virtual functions.)
    - Always define methods first the members
    - Always declear `public`, `private` and `protected` explicitly; Exemptions:
      - A class have no member or method of this type, if `MyClass` have nether a private member nor a private method, there will be no `private` in `MyClass`
    - Members and methods use different define regions
  - **Marco**
    - Use `__` for local marco variables, e.g. `__INF__`, these variables should not use outside local file; Exemptions:
      - Global definations and math constants, e.g. `__PI__`, `__THREADS_LIMIT__`(this will use in multiple modules)
  - Never use `auto` for a variable defination; Exemptions:
    - lambda expression
    - the type name is longer than 20 letters
    - structured binding e.g. `auto[key, v]`
    - in a `for` loop that can easily know the type of the variable, e.g. `for(auto img: Images)`
  - When use compare expression, prefer constant value on left, e.g. `if(NULL == var)`
  - Always use namespace to note modules
  - Never use `using namespace` to avoid namespace ambiguous

The following table lists common prefixes.

| Prefix | Description |
| -------- | ------------- |
| a | Array |
| b | BOOL (int) |
| c | Char |
| cb | Count of bytes |
| cr | Color reference value |
| cx | Count of x (short) |
| dw | DWORD (unsigned long) |
| f | Flags (usually multiple bit values) |
| g_ | Global |
| h | Handle |
| i | Integer |
| l | Long |
| lp | Long pointer |
| n | Short int |
| p | Pointer |
| s | String |
| sz | Zero terminated String |
| tm | Text metric |
| u | Unsigned int |
| ul | Unsigned long (ULONG) |
| w | WORD (unsigned short) |
| x,y | x, y coordinates (short) |
