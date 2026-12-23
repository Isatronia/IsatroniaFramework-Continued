# Internationalization

English | [中文](architecture.zh.md)

## Locale detection

[CheckLocal](../../../IsatroniaFrame/Isatronia/I18n/I18n.cpp) reads the current Windows thread locale with `GetThreadLocale` and converts its identifier to a wide locale name with `LCIDToLocaleName`. If conversion fails, the function throws `std::runtime_error`. The diagnostic mentions English, but callers must handle fallback themselves.

## Language and dictionary state

In `Isatronia::I18N`, [I18n.h](../../../IsatroniaFrame/Isatronia/I18n/I18n.h) declares `DisplayLanguage` values for English and simplified Chinese. Calling `LanguageConfig::setLanguageLocal` stores a string on that instance. It does not populate the shared `CoreDict` map.

The dictionary is a stub. `loadDictFromeLocal` performs no file I/O and `getStringByKey` returns an empty wide string for every key. A successful locale lookup therefore gives no indication that translations are available.
