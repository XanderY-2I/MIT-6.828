## Lab9: mmap

### 一、实验目标

本实验实现 xv6 的内存映射文件机制，核心包括：

1. `mmap(addr, len, prot, flags, fd, offset)`
2. `munmap(addr, len)`
3. 懒分配（page fault 时再分配物理页并读文件）
4. `MAP_SHARED` 回写、`MAP_PRIVATE` 不回写
5. `fork/exit` 与 mmap 区域的正确继承与回收

按本次实验约定，重点完成功能测试项；`time.txt` 不作为本轮实现目标。

---

### 二、总体设计

#### 1. VMA 数据结构

在进程结构中新增固定大小 VMA 表（`NVMA=16`），每项记录：

1. 是否使用
2. 起始地址与长度
3. `prot` 权限
4. `flags`（`MAP_SHARED/MAP_PRIVATE`）
5. 文件偏移 `offset`
6. 关联文件指针 `struct file *f`

设计上采用固定数组而非动态分配，符合 xv6 内核内存管理风格与实验提示。

#### 2. mmap 行为

`sys_mmap` 只做以下工作：

1. 参数合法性检查（本实验假设 `addr=0`, `offset=0`）
2. 校验文件访问权限与映射权限兼容性
3. 在用户空间可用区选择一段虚拟地址（不立即分配物理页）
4. 新建 VMA，`filedup()` 提升文件引用计数

即：mmap 建立的是“虚拟内存区域元数据”，不是“立即建立页表映射”。

#### 3. 缺页异常懒分配

在 `usertrap` 里捕获用户态缺页异常（load/store/exec page fault），流程：

1. 根据 fault VA 找到对应 VMA
2. 检查访问类型是否被 `prot` 允许
3. `kalloc()` 分配物理页并清零
4. 按 `VMA.offset + (va - vma.addr)` 用 `readi` 从文件读入页内容
5. 按 `prot` 生成 PTE 权限并 `mappages` 建立映射

这样满足“懒分配”的实验要求，也保证大文件 mmap 的低启动成本。

#### 4. munmap 行为

`sys_munmap` 调用统一移除逻辑，支持实验约束下的三种场景：

1. 从区域开头 unmap
2. 从区域末尾 unmap
3. 整段 unmap

处理步骤：

1. 定位 VMA 并验证区间合法
2. 若 `MAP_SHARED`，把已映射页内容回写文件
3. 逐页 `uvmunmap` 解除映射（仅对已映射页处理）
4. 更新或释放 VMA（整段时 `fileclose`）

#### 5. exit / fork 语义

1. `exit`：对所有活动 VMA 执行清理（效果等价于逐段 munmap）。
2. `fork`：复制父进程 VMA 元数据，并对每个 VMA 的文件执行 `filedup`。

子进程访问 mmap 区域时，允许在缺页处理中重新分配自己的物理页（不强制共享同一物理页），符合实验允许的简化实现。

---

### 三、关键代码改动

#### 1. 结构与接口

1. `kernel/proc.h`：新增 `struct vma` 和 `proc.vmas[NVMA]`
2. `kernel/defs.h`：声明 mmap 辅助函数接口

#### 2. 进程侧 mmap 核心逻辑

`kernel/proc.c` 新增：

1. VMA 查找与重叠判断
2. `mmap_create`
3. `mmap_remove`
4. `mmap_handle_pagefault`
5. `mmap_copy_vmas`
6. `mmap_proc_exit`

并在 `allocproc/fork/exit` 集成对应逻辑。

#### 3. trap 路径

`kernel/trap.c`：在 `usertrap` 增加 page fault 分支，调用 `mmap_handle_pagefault`。

#### 4. syscall 接线

1. `kernel/syscall.h`：新增 `SYS_mmap`、`SYS_munmap`
2. `kernel/syscall.c`：注册 syscall handler
3. `kernel/sysfile.c`：实现 `sys_mmap` 和 `sys_munmap`
4. `user/user.h`：声明用户态 API
5. `user/usys.pl`：生成汇编 syscall stub

---

### 四、测试结果

执行命令（跳过 time）：

```bash
./grade-lab-mmap "mmaptest: mmap basic" "mmaptest: mmap private" "mmaptest: mmap read-only" "mmaptest: mmap read/write" "mmaptest: mmap dirty" "mmaptest: not-mapped unmap" "mmaptest: lazy access" "mmaptest: two files" "mmaptest: fork_test" "mmaptest: munmap_noaccess" "mmaptest: read_only_write" "usertests"
```

结果：

1. mmaptest 全部子项通过
2. usertests 通过

说明：本实验要求的核心功能均已达标。

---

### 五、Debug 过程（重点记录）

#### 问题 1：编译阶段结构体不完整类型错误

现象：

1. 在 `proc.c` 访问 `v->f->ip`、`f->readable` 时编译失败
2. 报错指向 `struct file` 不完整类型

原因：

1. `proc.c` 只看到前置声明，未包含 `file.h` 及其依赖头

修复：

1. 在 `proc.c` 补齐头文件依赖（`file.h`, `fs.h`, `sleeplock.h`）

结果：

1. 编译通过，进入功能测试阶段。

#### 问题 2：`mmap dirty` 失败（`dirty read #2`）

现象：

1. `mmaptest` 在 `test mmap dirty` 失败
2. 日志提示读取第二段数据长度异常

定位：

1. `munmap` 的 `MAP_SHARED` 回写按整页写回
2. 对原始文件末尾不足一页的区域也写满，导致文件被错误扩展

修复：

1. 回写前检查 `foff` 与文件当前大小关系
2. 将每次回写长度截断到文件剩余有效字节
3. 超出文件大小部分跳过回写

结果：

1. `mmap dirty` 通过
2. 后续依赖项（two files / fork / munmap_noaccess / read_only_write）也全部通过。

---

### 六、总结

本实验最终完成了 mmap 子系统的最小可用实现，满足 xv6 实验要求：

1. 建立 VMA 抽象
2. 懒分配缺页装入
3. `MAP_SHARED` 回写与 `MAP_PRIVATE` 隔离
4. `munmap` 分段解除
5. `fork/exit` 生命周期一致性处理

并通过了 `mmaptest` 与 `usertests -q` 的验证。

