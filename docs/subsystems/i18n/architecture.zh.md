# 国际化

[English](architecture.md) | 中文

## 区域设置检测

[CheckLocal](../../../IsatroniaFrame/Isatronia/I18n/I18n.cpp) 用 `GetThreadLocale` 读取当前 Windows 线程的区域设置，再用 `LCIDToLocaleName` 将标识符转换为宽字符串名称。转换失败时会抛出 `std::runtime_error`。尽管错误消息提到英语，调用方仍需自行处理语言回退。

## 语言与词典状态

[I18n.h](../../../IsatroniaFrame/Isatronia/I18n/I18n.h) 在 `Isatronia::I18N` 中声明了 `DisplayLanguage` 的英语和简体中文枚举值。调用 `LanguageConfig::setLanguageLocal` 只会在当前实例保存字符串，不会填充 `CoreDict` 的共享映射。

词典尚未实现。`loadDictFromeLocal` 不读取文件，`getStringByKey` 对所有键都返回空宽字符串。因此，检测到区域设置并不表示已有可用译文。
