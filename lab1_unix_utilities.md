# Lab1: Xv6 and Unix utilities 实验报告

## 1. 实验目标

本实验基于 xv6 实现一组 Unix 风格用户态工具，熟悉以下内容：

- xv6 用户态程序结构与系统调用接口
- 进程创建与同步（fork、wait）
- 管道通信（pipe、read、write）
- 目录遍历与递归
- 命令参数处理与输入输出重定向

## 2. 环境与准备

已完成 xv6-labs-2024 环境搭建与启动验证，可正常执行 make qemu 并进入 xv6 shell。

## 3. 实现内容

### 3.1 sleep（easy）

- 文件：user/sleep.c
- 功能：实现 sleep ticks 命令，按用户输入的 tick 数调用 sleep 系统调用。
- 关键点：
	- 参数个数检查
	- 字符串转整数（atoi）
	- 非法参数处理（如负数）

### 3.2 pingpong（easy）

- 文件：user/pingpong.c
- 功能：父子进程通过两条管道完成一次字节级 ping-pong。
- 关键点：
	- 建立两条单向管道（父->子、子->父）
	- 子进程读取后输出 received ping，再写回
	- 父进程读取后输出 received pong
	- 正确关闭不使用的文件描述符，避免资源泄露

### 3.3 primes（moderate/hard）

- 文件：user/primes.c
- 功能：使用并发管道筛法输出 2 到 280 的质数。
- 关键点：
	- 每层筛子进程读取一个新质数并打印
	- 为后续数字创建新的过滤管道与子进程
	- 传递 32 位整数，避免文本解析复杂性
	- 及时关闭读写端并 wait 子进程，保证管线正确退出

### 3.4 find（moderate）

- 文件：user/find.c
- 功能：递归查找目录树中指定文件名。
- 关键点：
	- 参考 ls.c 读取目录项
	- 递归下降子目录
	- 跳过 . 与 .. 防止无限递归
	- 使用 strcmp 做字符串比较

### 3.5 xargs（moderate）

- 文件：user/xargs.c
- 功能：从标准输入逐行读取参数，按行执行一次命令。
- 关键点：
	- 按字符读取，遇到换行触发一次 fork + exec
	- 将输入行追加到基础命令参数后
	- 父进程 wait，保证串行执行
	- 处理末尾无换行的最后一行

## 4. Makefile 修改

在 UPROGS 中添加了以下程序，使其可被编译并打包进 xv6 文件系统：

- _sleep
- _pingpong
- _primes
- _find
- _xargs

## 5. 测试与结果

### 5.1 分项测试

以下测试均通过：

- grade-lab-util sleep
- grade-lab-util pingpong
- grade-lab-util primes
- grade-lab-util find
- grade-lab-util xargs

### 5.2 全量测试

- 执行 make grade
- 最终得分：110/110

## 6. 提交文件

本次实验新增或修改的核心文件如下：

- Makefile
- user/sleep.c
- user/pingpong.c
- user/primes.c
- user/find.c
- user/xargs.c
- time.txt

## 7. 实验总结

通过本实验掌握了 xv6 用户态工具开发流程，重点理解了进程与管道模型在并发程序中的使用方式，尤其是在 primes 中对文件描述符关闭时机与进程退出顺序的处理。整体上，实验目标全部完成，测试全部通过。
