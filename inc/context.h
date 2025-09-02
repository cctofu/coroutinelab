#pragma once
#include <assert.h>
#include <cstdint>
#include <functional>
#include <tuple>
#include <type_traits>

enum class Registers : int {
  RAX = 0,
  RDI,
  RSI,
  RDX,
  R8,
  R9,
  R10,
  R11,
  RSP,
  RBX,
  RBP,
  R12,
  R13,
  R14,
  R15,
  RIP,
  RegisterCount
};

extern "C" {
void coroutine_entry();
void coroutine_switch(uint64_t *save, uint64_t *restore);
}

struct basic_context {
  uint64_t *stack;
  uint64_t stack_size;
  uint64_t caller_registers[(int)Registers::RegisterCount];
  uint64_t callee_registers[(int)Registers::RegisterCount];
  bool finished;
  bool ready;
  std::function<bool()> ready_func;

  basic_context(uint64_t stack_size)
      : finished(false), ready(true), stack_size(stack_size) {
    stack = new uint64_t[stack_size];

    // TODO: Task 1
    // 在实验报告中分析以下代码
    // 对齐到 16 字节边界
    uint64_t rsp = (uint64_t)&stack[stack_size - 1];
    rsp = rsp - (rsp & 0xF);
  
    void coroutine_main(struct basic_context * context);

    callee_registers[(int)Registers::RSP] = rsp;
    // 协程入口是 coroutine_entry
    callee_registers[(int)Registers::RIP] = (uint64_t)coroutine_entry;
    // 设置 r12 寄存器为 coroutine_main 的地址
    callee_registers[(int)Registers::R12] = (uint64_t)coroutine_main;
    // 设置 r13 寄存器，用于 coroutine_main 的参数
    callee_registers[(int)Registers::R13] = (uint64_t)this;
  }

  ~basic_context() { delete[] stack; }

  virtual void run() = 0;
  virtual void resume() = 0;
};

// TODO: Task 1
// 在实验报告中分析以下代码
void coroutine_main(struct basic_context *context) {
  context->run();
  context->finished = true;
  coroutine_switch(context->callee_registers, context->caller_registers);

  // unreachable
  assert(false);
}

extern __thread basic_context *g_current_context;

// boilerplate code to handle variadic function arguments
#define EXPAND_CALL_0(args)
#define EXPAND_CALL_1(args) (std::get<0>(args))
#define EXPAND_CALL_2(args) EXPAND_CALL_1(args), (std::get<1>(args))
#define EXPAND_CALL_3(args) EXPAND_CALL_2(args), (std::get<2>(args))
#define EXPAND_CALL_4(args) EXPAND_CALL_3(args), (std::get<3>(args))
#define EXPAND_CALL_5(args) EXPAND_CALL_4(args), (std::get<4>(args))
#define EXPAND_CALL_6(args) EXPAND_CALL_5(args), (std::get<5>(args))
#define EXPAND_CALL_7(args) EXPAND_CALL_6(args), (std::get<6>(args))

#define CALLER_IMPL(func, x, args)                                             \
  if constexpr (std::tuple_size_v<std::decay_t<decltype(args)>> == x)          \
  func(EXPAND_CALL_##x(args))

#define CALL(func, args)                                                       \
  CALLER_IMPL(func, 0, args);                                                  \
  CALLER_IMPL(func, 1, args);                                                  \
  CALLER_IMPL(func, 2, args);                                                  \
  CALLER_IMPL(func, 3, args);                                                  \
  CALLER_IMPL(func, 4, args);                                                  \
  CALLER_IMPL(func, 5, args);                                                  \
  CALLER_IMPL(func, 6, args);                                                  \
  CALLER_IMPL(func, 7, args);

/**
 * @brief
 * 协程运行时资源管理。存储了协程函数，以及协程函数的运行时栈即寄存器内容等。
 *
 * @tparam F 协程函数类
 * @tparam Args 协程函数所需要的参数列表
 * 在当前情况下，协程函数支支持展开至多 7 个参数。
 * 如果需要更多的参数需要
 *   1. 参考修改 CALL 的宏定义以及添加对应的 EXPAND_CALL_X 的宏定义。
 *   2. 需要修改构造函数中的 static_assert。
 */
template <typename F, typename... Args>
struct coroutine_context : public basic_context {
  F f;
  std::tuple<Args...> args;

  // construct a stacked coroutine, with stack size 16 KB
  coroutine_context(F f, Args... args)
      : f(f), args(std::tuple<Args...>(args...)),
        basic_context(16 * 1024 / sizeof(uint64_t)) {
    static_assert(sizeof...(args) <= 7);
  }

  // construct a stacked coroutine, with stack_size (in KB)
  coroutine_context(uint64_t stack_size, F f, Args... args)
      : f(f), args(std::tuple<Args...>(args...)),
        basic_context(stack_size * 1024 / sizeof(uint64_t)) {
    static_assert(sizeof...(args) <= 7);
  }

  /**
   * @brief 恢复协程函数运行。
   * TODO: Task 1
   * 你需要保存 callee-saved 寄存器，并且设置协程函数栈帧，然后将 rip 恢复到协程
   * yield 之后所需要执行的指令地址。
   */
  virtual void resume() {
    // 调用 coroutine_switch
    // 在汇编中保存 callee-saved 寄存器，设置协程函数栈帧，然后将 rip 恢复到协程 yield 之后所需要执行的指令地址。
    coroutine_switch(caller_registers, callee_registers);
  }
  /**
  * @brief 完成 sleep 函数
  *
  * TODO: Task 2
  * 你需要完成 sleep 函数。
  * 此函数的作用为：
  *  1. 将协程置为不可用状态。
  *  2. yield 协程。
  *  3. 在至少 @param ms 毫秒之后将协程置为可用状态。
  */
  void yield() {
  if (!g_pool->is_parallel) {
    // 从 g_pool 中获取当前协程状态
    auto context = g_pool->coroutines[g_pool->context_id];
    // 调用 coroutine_switch 切换到 coroutine_pool 上下文
    coroutine_switch(callee_registers, caller_registers);
    }
  }
  void sleep(uint64_t ms) {
    //从g_pool中获取当前协程
    auto context = g_pool->coroutines[g_pool->context_id];
    //将当前的准备状态设置为不可使用
    context->ready = false;
    //获取当前时间， 如果已经超时，ready_func 就会返回 true
    auto cur = get_time;
    context->ready_func = [cur, ms](){
      return std::chrono::duration_cast<std::chrono::milliseconds>(get_time() - cur).count() >= ms;};
    //用coroutine_switch 切换到 coroutine_pool 上下文
    coroutine_switch(context->callee_registers, context->caller_registers);
  }

  virtual void run() { CALL(f, args); }
};