# 计算机系统概论-协程实验报告
----------
张凯文 计11 2020080094

> ### Task 1： 基础协程库
----------
#### 代码填充
1. **serial_execute_all( ) 函数**
完成的思路就是先找出程序中未完成的协程，在记录未完成数量后通过 while 循环逐步解决所有的协程， 在完成一个协程后就减少未完成的数量，直到没有剩余未完成的协程为止。

        //查询到有多少个未完成的协程
        int unfinished = 0;
        for (size_t i = 0; i < coroutines.size(); i++){
            if (coroutines[i]->finished == false){
                unfinished++;
            }
        }

        //如果还有未完成的协程就一直
        while (unfinished > 0) {
            //轮询
            for (size_t i = 0; i < coroutines.size(); i++) {
                //协程已经准备好执行，但没有被完成
                if (!coroutines[i]->finished) {
                    //标记id号
                    context_id = i;
                    //resume 程序
                    coroutines[i]->resume(); 
                    //如果协程已经完成，将总未完成协程数量减少
                    if (coroutines[i]->finished) {
                        unfinished--; 
                    }
                }
            }
        }

2. **resume( ) 函数**
实现了切入和切出两个功能：
切入 resume 是在当前运行调度器时选择一个协程，将调度器目前的寄存器存入caller，再将callee存的寄存器恢复。

        //切入
        virtual void resume() {
        // 在汇编中保存 callee-saved 寄存器，设置协程函数栈帧，然后将 rip 恢复到协程 yield 之后所需要执行的指令地址。
            coroutine_switch(caller_registers, callee_registers);
        }

3. **yield( ) 函数**
切出 yield 则是在当前运行协程时切换回调度器，把当前协程的寄存器存入callee，再将caller存的寄存器恢复。

        

        //切出
        void yield() {
            if (!g_pool->is_parallel) {
                // 从 g_pool 中获取当前协程状态
                auto context = g_pool->coroutines[g_pool->context_id];
                // 调用 coroutine_switch 切换到 coroutine_pool 上下文 
                coroutine_switch(callee_registers, caller_registers);
            }
        }

4. **coroutine_switch**
填补了 context.S 文件中的汇编代码。实现思路是保存当前 callee-saved 寄存器到 %rdi 指向的上下文，再用 %rsi 指向的上下文中的 callee-saved 寄存器将当前callee-saved 寄存器覆盖。

            coroutine_switch:
            # TODO: Task 1
            # 保存 callee-saved 寄存器到 %rdi 指向的上下文
            # 保存的上下文中 rip 指向 ret 指令的地址（.coroutine_ret）
            movq %rax, 120(%rdi)
            movq %rsp, 64(%rdi)
            movq %rbx, 72(%rdi)
            movq %rbq, 80(%rdi)
            movq %r12, 88(%rdi)
            movq %r13, 96(%rdi)
            movq %r14, 104(%rdi)
            movq %r15, 112(%rdi)
            # 保存的上下文中 rip 指向 ret 指令的地址
            leaq .coroutine_ret(%rip), %rax
            movq %rax, 120(%rdi)

            # 从 %rsi 指向的上下文恢复 callee-saved 寄存器
            # 最后 jmpq 到上下文保存的 rip
            movq 64(%rsi), %rsp
            movq 72(%rsi), %rbx 
            movq 80(%rsi), %rbp
            movq 88(%rsi), %r12 
            movq 96(%rsi), %r13
            movq 104(%rsi), %r14
            movq 112(%rsi), %r15
            jmpq *120(%rsi)

#### 栈中变化
下面图片先是标记出了从调度函数切换到协程1，然后就是从协程1切换调度函数。 其中过程中左红色字体标记了CPU切换过程中的示意，黑色字体则是描述了系统的内存部分。
![](/assets/pic.png)

#### 总体分析
在最初开始的协程状态，basic_context 这个结构体会模拟一个协程。在构造函数中申请 stack_size 字节大的空间。其实际用处是用来模拟被调用协程的函数栈帧。然后将 %rsp 指向了这里的空间和16字节对齐的地址。

      
        uint64_t rsp = (uint64_t)&stack[stack_size - 1];
        rsp = rsp - (rsp & 0xF);
        callee_registers[(int)Registers::RSP] = rsp;

在这之后，RIP（初始代码）会指向 coroutine_entry，R12 会存放 coroutine_main 的地址，R13 则是存放 this，也就是当前 basic_context 的地址。

        // 协程入口是 coroutine_entry
        callee_registers[(int)Registers::RIP] = (uint64_t)coroutine_entry;
        // 设置 r12 寄存器为 coroutine_main 的地址
        callee_registers[(int)Registers::R12] = (uint64_t)coroutine_main;
        // 设置 r13 寄存器，用于 coroutine_main 的参数
        callee_registers[(int)Registers::R13] = (uint64_t)this;

这么做可以正确的初始化 callee_register, 而在第一次调用协程的resume函数时, coroutine_switch 函数就会将:
- callee_register[(int)Registers::RSP] 赋值给真的 rsp 寄存器。
- callee_register[(int)Registers::R12] 赋值给真的 r12 寄存器。
- callee_register[(int)Registers::R13] 赋值给真的 r13 寄存器。
- 并在结束后 jmp 至 callee_register[(int)Registers::RIP]的地址，coroutine_entery 函数。

coroutine_entry 函数则会将r13寄存器赋值到rdi，其中的地址就是当前 basic_context 的地址。完成后再调用 r12 寄存器中的函数地址，也就是 coroutine_main 函数。

        coroutine_entry:
            movq %r13, %rdi
            callq *%r12
 
coroutine main 函数会执行协程，并在执行完成后将执行完的程序的 finished 标记为 true。并且将coroutine_switch 的控制权再切换回 caller_registers。

        context->run();
        context->finished = true;
        coroutine_switch(context->callee_registers, context->caller_registers);

但在函数中 run() 的运行过程有可能回调用 yield() 函数。如果这种情况发生， 就会将当前context存到callee_registers， 然后直接将控制权返还给 caller_registers。在后面可以通过 resume() 的函数再次将callee_registers的内容读出，继续运行。

在代码部分就能看到 serial_execute_all() 函数会查询到所有未完成的协程，并通过 resume() 函数中的 coroutine_switch 将控制权交替，这样一直循环至所有未完成的协程都已经完成。
> ## Task 2：Sleep Sort
----------
#### 代码填充
1. **sleep( )函数**
函数主要的作用就是让协程进入准备状态，并对于他们的准备状态进行计时。这个函数主要是辅助 ready_func( )函数判断时间有没有到。

        //从g_pool中获取当前协程
        auto context = g_pool->coroutines[g_pool->context_id];
        //将当前的准备状态设置为不可使用
        context->ready = false;
        //获取当前时间， 如果已经超时，ready_func 就会返回 true
        auto cur = get_time;
        context->ready_func = [cur, ms](){
            return std::chrono::duration_cast<std::chrono::milliseconds>(get_time() 
            - cur).count() >= ms;};
        }
        //用coroutine_switch 切换到 coroutine_pool 上下文
        coroutine_switch(context->callee_registers, context->caller_registers);

2. **serial_execute_all( )函数**
在有了ready会为false的协程后，就需要对 serial_execute_all 函数 做出相应的调整。可以从下面的代码看出来程序会找出当前ready为false但达到ready_func()给定时间的协程，并将他们标记为 true。除此之外，还需要在找到未完成协程时保证它的准备状态是true的，否则就不继续执行。

        //如果还有未完成的协程就一直
        while (unfinished > 0) {
            //轮询
            for (size_t i = 0; i < coroutines.size(); i++) {
                //将准备好的协程标记
                if (!coroutines[i]->ready && coroutines[i]->ready_func()) {
                    coroutines[i]->ready = true;
                }
                //协程已经准备好执行，但没有被完成
                if (coroutines[i]->ready && !coroutines[i]->finished) {
                    //标记id号
                    context_id = i;
                    //resume 程序
                    coroutines[i]->resume(); 
                    //如果协程已经完成，将总未完成协程数量减少
                    if (coroutines[i]->finished) {
                    unfinished--; 
                    }
                }
            }
        }

#### 运行情况
因为 sleep_sort.cpp 中设置了协程n号就会 "sleep" n 毫秒，然后打印所以根据 READMEmd 给的模拟输入，运行情况在以下的图中显示：

输入:
>5
1 3 4 5 2

![](/assets/sleep_sort.png)

程序中调度器会不停的在这些协程中寻找可以运行的协程，在任意一个协程的sleep时间到达时检测到它。因此上面的案例中会在携程1号后执行协程2号，因为2号的sleep时间只有2ms，然后依次的找到3，4，5号协程。
#### 优化
当前的轮询ready_func( )的效率效率没有很高，所以一种优化的方式可以给所有的协程一个类似于操作系统中stride的调度方法，然后对于这些stride通过队列的方式进行排序。这样在resume( )函数被调用后就不需要轮询找到ready_func是否为true，而只用从队列的头元素开始运行。

> ## Task 3：优化二分查找
----------
#### 代码填充
**lookup_coroutine**
通过 __builtin_prefetch 可以预取容易产生缓存缺失的内存，比较容易产生缓存缺失的内存会是二分查找时下限与上限之间的中间点，也就是代码中的
table[probe]。 但预取缓存在时间上有可能会耗时很长，所以调用 __builtin_prefetch 后需要调用 yield 函数，切换到其它协程。这样也能让整体的时间缩减。

        // 使用 __builtin_prefetch 预取容易产生缓存缺失的内存 
        __builtin_prefetch(&table[probe]);
        yield();

#### 性能提升

1. **loops** 查找的数量
    |  实验序号   | loops  | naive (ns/search) | naive (ns/access) | coroutine batched  (ns/search) |  coroutine batched  (ns/access) |
    |  ----  | ----  | ---- | ---- | ---- | ---- | 
    | 1  | 95 | 3053.21 | 94.23 | 2498.33 | 78.04 | 
    | 2  | 1005 | 2571.54 | 88.31 | 1648.31 | 51.22 |
    | 3  | 10000 | 3166.75 | 115.12 | 1820.31 | 64.12 |
    | 4  | 100000 | 2624.03 | 68.76 | 1723.93 | 54.87 |
    | 5  | 1000000 | 4643.43 | 145.12 | 2105.67 | 67.48 |
    | 6  | 10000000 | 3881.54 | 90.04 | 1789.43 | 56.21 |

    数据分析：
    - 当loops 的比较小的时候，数据的波动会比较大，也没有明显的规律。
    - 对于loops而言，不同数量的loops在性能上效果接近，没有很明显的规律显示大量的loops或小量的loops会对性能有明显的影响。

2. **log2_bytes** 查询的数组大小
    |  实验序号   | log2_bytes  | naive (ns/search) | naive (ns/access) | coroutine batched  (ns/search) |  coroutine batched  (ns/access) |
    |  ----  | ----  | ---- | ---- | ---- | ---- |
    | 1  | 2 | 7 | 3.5 | 136.67 | 74.54 |
    | 2  | 8 | 13.41 | 1.34 | 403.93 | 52.31 |
    | 3  | 14 | 27.65 | 2.34 | 639.84 | 48.29 |
    | 4  | 20 | 213.42 | 13.49 | 948.23 | 43.63 |
    | 5  | 26 | 915.73 | 32.86 | 1254.05 | 44.57 |
    | 6  | 32 | 1987.26 | 64.57 | 1804.31 | 51.31 |
    数据分析：
    - 随着log_2bytes逐步增大，naive 和 coroutine_batch 的 ns access 也会明显的提升。这是因为数据量较少的时候log_2bytes会放在高速的缓存，但一旦数据量开始变大就只能放在低速缓存中了。
    - 对于log2_byes而言，log2_bytes越大，性能的提升就会越明显。

3. **batch_size** 协程的数量
    |  实验序号   | batch_size  | naive (search) | naive (access) | coroutine batched  (search) |  coroutine batched  (access) | 优化 | 
    |  ----  | ----  | ---- | ---- | ---- | ---- | ---- 
    | 1  | 2 | 1920.34 | 60.58 | 6487.12 | 204.34 | -223.45% |
    | 2  | 4 | 1953.75 | 62.47 | 3146.56 | 93.23 | -62.70% |
    | 3  | 10 | 4385.93 | 137.59 | 2391.52 | 61.75 | 53.29% |
    | 4  | 20 | 1865.49 | 59.30 | 1798.93 | 54.38 | 7.23% |
    | 5  | 50 | 2156.26 | 63.96 | 2630.54 | 80.45 | -21.47% |
    | 6  | 100 | 2004.37 | 64.93 | 3245.67 | 94.23 | -54.12% |
    数据分析：
    - 档batch_size增加时，性能的提升幅度会先增加再减少， 这主要可能是因为对于数据量太小的时候，一个协程预先去数据还没有取到就已经轮到协程进行。而数据量过大的时候协程在预先取完数据还需要等上很久才能轮到当前协程resume。这也就导致只有在居中的数据量时程序会有明显的优化。

### 总结和感想
此次协程帮助我我增强了对于不同函数栈帧的理解，也通过这次机会更加的巩固了我对于汇编代码以及寄存器这些我之前只在课上听到的东西。对于我一个非常需要动手才能理解东西的而言，这次实验帮助了我对于这门课程总体的理解。
也非常感谢助教在习题课上的细心讲解，当时刚发布的时候还担心会没有办法完全理解代码其中的含义，但听过习题课以及跟同学们探讨过很多问题过后还是很顺利的完成了这次的实验。

### 参考资料
这次实验与计11洪楚烨同学和计11胡程鹏同学进行了探讨。
