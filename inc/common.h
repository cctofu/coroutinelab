#pragma once
#include "context.h"
#include "coroutine_pool.h"
#include <cstdlib>

// 获取当前时间
auto get_time() { return std::chrono::system_clock::now(); }

/**
 * @brief yield函数
 *
 * TODO: Task 1
 * 协程主动暂停执行，保存协程的寄存器和栈帧。
 * 将上下文转换至 coroutine_pool.serial_execute_all() 中的上下文进行重新的
 * schedule 调用。
 */



