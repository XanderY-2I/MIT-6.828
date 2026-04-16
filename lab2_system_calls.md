# Lab2: Xv6 and system calls 实验报告

## 1. 实验目标

本实验围绕 xv6 系统调用机制展开，重点熟悉以下内容：

- 用户态到内核态的系统调用路径
- 系统调用号与分发机制（syscall table）
- 进程结构扩展与 fork 继承行为
- 利用内存残留漏洞进行攻击验证

## 2. 环境与准备

已在 xv6-labs-2024 中完成 Lab2 对应代码实现，并在当前分支完成编译与分项测试。

## 3. 实现内容

### 3.1 System call tracing（moderate）

- 目标：新增 trace 系统调用，实现按掩码追踪系统调用返回信息。
- 实现要点：
	- 在用户态新增 trace 原型与系统调用桩函数。
	- 在内核中分配新的系统调用号，并接入 syscall 分发表。
	- 在进程结构体中新增 tracemask 字段。
	- 在 fork 中继承父进程 tracemask，保证对子进程生效。
	- 在 syscall 返回路径中按掩码输出：pid、syscall 名称、返回值。

### 3.2 Attack xv6（moderate）

- 目标：仅修改 user/attack.c，利用实验中故意保留的内存残留泄露 secret。
- 实现要点：
	- 扩展用户态堆空间，扫描可能复用的旧页内容。
	- 根据 secret 写入模式匹配候选位置，提取 8 字节 secret。
	- 将 secret 写入文件描述符 2，满足 attacktest 检查逻辑。

### 3.3 Using gdb（easy）

- 该部分主要是调试与问答题，涉及 syscall 调用链、寄存器、panic 定位分析。
- 在个人练习场景下，核心编码任务已优先完成；若需要课程提交，可补 answers-syscall.txt。

## 4. 涉及文件修改

本次实验核心修改文件如下：

- Makefile
- kernel/proc.h
- kernel/proc.c
- kernel/syscall.h
- kernel/syscall.c
- kernel/sysproc.c
- user/user.h
- user/usys.pl
- user/attack.c

## 5. 测试与结果

### 5.1 分项测试

以下测试已通过：

- grade-lab-syscall trace（包含 trace 相关全部子项）
- grade-lab-syscall attack

### 5.2 全量测试

- 执行 make grade 后，功能项通过。
- 若未提供 answers-syscall.txt 与 time.txt，会在评分中扣除对应提交项分数。

## 6. 个人项目说明

本项目当前以个人学习为主，不以课程提交为目标，因此可不强制补充 time.txt 与 answers-syscall.txt。若后续用于提交，只需补齐这两个文件即可。

## 7. 实验总结

通过本实验深入理解了 xv6 系统调用从用户态到内核态的完整路径，并掌握了在 syscall 分发路径上扩展新功能（trace）的方式。同时，通过 attack 任务认识到内存初始化缺失引发的信息泄露风险，对操作系统中的安全与隔离问题有了更直观的理解。
