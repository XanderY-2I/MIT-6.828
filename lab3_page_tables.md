# Lab3: Xv6 and page tables 实验报告

## 1. 实验目标

本实验围绕 xv6 页表机制展开，重点掌握以下内容：

- 用户页表结构与 PTE 权限位含义
- 用户态与内核共享只读页（USYSCALL）
- 页表可视化打印（vmprint）
- 2MB 超页（superpage）的分配、映射、复制与回收

## 2. 环境与准备

在 pgtbl 分支完成实验代码开发，使用 pgtbltest 与 grade-lab-pgtbl 分项验证各任务。

## 3. 实现内容

### 3.1 Inspect user page table（easy，分析）

- 通过 pgtbltest 中 print_pgtbl 观察用户地址空间首尾页的映射。
- 根据 pte/pa/perm 输出理解每条映射对应的逻辑页面（代码段、数据段、用户栈、TRAPFRAME、TRAMPOLINE 等）。
- 对权限位进行解释：
	- PTE_V：有效映射
	- PTE_R/PTE_W/PTE_X：读写执行权限
	- PTE_U：用户态可访问

### 3.2 Speed up system calls（ugetpid，easy）

- 目标：为用户态提供 USYSCALL 只读共享页，加速 ugetpid()。
- 实现要点：
	- 在进程结构体中增加 usyscall 页面指针。
	- 在 allocproc() 分配并初始化 usyscall 页面，写入当前 pid。
	- 在 proc_pagetable() 将该页面映射到 USYSCALL 虚拟地址，权限设置为用户只读。
	- 在 freeproc()/proc_freepagetable() 中回收物理页并解除映射。

### 3.3 Print a page table（vmprint，easy）

- 目标：实现 vmprint()，按层次打印页表结构。
- 实现要点：
	- 递归遍历三级页表，仅打印有效 PTE。
	- 按深度输出缩进（" .."），打印 va/pte/pa。
	- 对叶子页与中间页表节点都进行可视化输出，便于调试。

### 3.4 Use superpages（moderate/hard）

- 目标：在满足条件时优先使用 2MB 超页，降低页表开销。
- 实现要点：
	- 在 kalloc.c 中新增超页分配器：superalloc/superfree。
	- 预留少量 2MB 对齐区域并维护独立 freelist。
	- 在 vm.c 中新增超页映射路径（L1 叶子 PTE）。
	- 在 uvmalloc() 中对齐且长度满足条件时优先分配超页。
	- 在 uvmunmap() 中识别并正确回收超页映射。
	- 在 uvmcopy() 中对超页采用共享映射 + 引用计数策略，避免 fork 额外消耗超页池。
	- 当超页池不足时，uvmalloc() 自动回退到普通 4KB 页，避免 sbrk 失败。

## 4. 涉及文件修改

本次实验核心修改如下：

- kernel/proc.h
- kernel/proc.c
- kernel/vm.c
- kernel/kalloc.c
- kernel/defs.h

## 5. 测试与结果

### 5.1 分项测试

以下测试均通过：

- grade-lab-pgtbl ugetpid
- grade-lab-pgtbl print_kpgtbl
- grade-lab-pgtbl superpg
- grade-lab-pgtbl usertests

### 5.2 全量测试

- 执行 make grade 后，功能相关测试通过。
- 若未提供 answers-pgtbl.txt 与 time.txt，会在评分中扣除对应提交项分数。

## 6. 个人项目说明

本项目以个人学习为主，不以课程提交为目标，因此可不强制补充 time.txt 与 answers-pgtbl.txt。若后续用于提交，只需补齐这两个文件即可。

## 7. 实验总结

通过本实验，系统掌握了 xv6 用户页表组织方式，以及 USYSCALL 共享页的典型设计思路。vmprint 的实现显著提升了页表调试效率。superpage 任务中，重点解决了“性能优化与内存可用性”之间的平衡问题：在支持 2MB 页的同时提供普通页回退，并通过引用计数共享机制保证 fork 场景稳定运行。整体上，实验目标已按顺序完成，关键测试通过。
