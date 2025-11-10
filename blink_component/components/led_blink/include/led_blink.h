#ifndef LED_BLINK_H
#define LED_BLINK_H

/**
 * @brief
 * __cplusplus 是一个由 C++ 编译器自动定义的宏
 * 当使用 .cpp 文件或 C++ 编译器编译时，这个宏存在
 * 在纯 C 编译器（如 GCC 编译 .c 文件）中，这个宏 不存在
 *
 *
 * extern "C" 是什么？这是 C++ 的语法，用于告诉 C++ 编译器：
 * “下面这些函数/变量虽然是用 C++ 编译的，但它们的命名和调用方式要遵循 C 语言规则。”
 * 关键原因：C 和 C++ 的函数名修饰（Name Mangling）不同
 * 语言	函数名处理方式
 *  C	函数名直接对应符号名   例如：blink_led → 符号 _blink_led（或 blink_led）
 * C++	支持函数重载 → 编译器会“修饰”名字（mangling） 例如：blink_led(uint8_t) → 可能变成 _Z10blink_ledh

 */
#ifdef __cplusplus
extern "C"
{
#endif

#include <stdint.h>

    // Function declarations
    void blink_led(uint8_t s_led_state);
    void configure_led(void);

#ifdef __cplusplus
}
#endif

#endif /* LED_BLINK_H */