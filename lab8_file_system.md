## Lab8: File System

### 一、实验目标

本实验包含两个部分：

1. 支持大文件（large files）：在 inode 中加入 doubly-indirect block，使文件最大块数从 268 提升到 65803。
2. 支持符号链接（symbolic links）：实现 `symlink(target, path)`，并在 `open()` 中支持跟随符号链接及 `O_NOFOLLOW`。

---

### 二、实现概述

#### 1. Large files

原始 xv6 inode 布局是：

1. 12 个 direct block
2. 1 个 singly-indirect block

我将其改为：

1. 11 个 direct block
2. 1 个 singly-indirect block
3. 1 个 doubly-indirect block

并保持 on-disk inode 大小不变（仅调整地址项语义）。

核心修改：

1. `NDIRECT` 从 12 改为 11。
2. 新增 `NDOUBLY_INDIRECT = NINDIRECT * NINDIRECT`。
3. `MAXFILE = NDIRECT + NINDIRECT + NDOUBLY_INDIRECT`。
4. `struct dinode` 与 `struct inode` 的 `addrs[]` 统一为 `NDIRECT+2`。
5. 在 `bmap()` 中新增 double-indirect 映射逻辑（按两级索引分解 `bn`）。
6. 在 `itrunc()` 中新增 double-indirect 回收逻辑（先释放二级数据块，再释放一级间接块，再释放双间接根块）。

---

#### 2. Symbolic links

我实现了 `symlink` syscall，并让 `open()` 能识别与跟随符号链接。

核心修改：

1. 新增文件类型 `T_SYMLINK`。
2. 新增打开标志 `O_NOFOLLOW`（不跟随软链接）。
3. 新增 syscall 编号 `SYS_symlink`，并在用户态/内核态完成接线：
	- `kernel/syscall.h`
	- `kernel/syscall.c`
	- `user/usys.pl`
	- `user/user.h`
4. `sys_symlink(target, path)`：
	- 使用 `create(path, T_SYMLINK, ...)` 创建符号链接 inode。
	- 将 `target` 字符串（含结尾 `\0`）写入该 inode 数据区。
5. `sys_open()` 跟随逻辑：
	- 非 `O_NOFOLLOW` 时，若打开到 `T_SYMLINK`，读取其 target 并 `namei()` 继续解析。
	- 递归深度上限设为 10，用于环检测近似处理（超过返回失败）。

---

### 三、关键文件改动

1. `kernel/fs.h`
2. `kernel/file.h`
3. `kernel/fs.c`
4. `kernel/stat.h`
5. `kernel/fcntl.h`
6. `kernel/syscall.h`
7. `kernel/syscall.c`
8. `kernel/sysfile.c`
9. `user/user.h`
10. `user/usys.pl`
11. `Makefile`（fs lab 下加入 `_symlinktest`）

---

### 四、测试与结果

按实验核心项执行（不含 time）：

```bash
./grade-lab-fs "running bigfile" "symlinktest: symlinks" "symlinktest: concurrent symlinks" "usertests"
```

结果：

1. `running bigfile`: OK（约 151.9s）
2. `symlinktest: symlinks`: OK
3. `symlinktest: concurrent symlinks`: OK
4. `usertests`: OK（约 206.4s）

说明：

1. `bigfile` 已可写到 65803 blocks。
2. 符号链接功能与并发场景测试通过。
3. 全量用户态回归（`usertests -q`）通过。

---

### 五、Debug 过程记录

这次主要调试点集中在两个位置。

#### 1. double-indirect 边界与回收

最容易出错的是 `bn` 分段和回收路径：

1. 先 direct，再 single-indirect，再 double-indirect。
2. double-indirect 要拆成两层索引：
	- 第一级：`bn / NINDIRECT`
	- 第二级：`bn % NINDIRECT`
3. `itrunc()` 必须完整释放三级结构，否则会泄漏块并影响后续测试。

我在实现时重点检查：

1. 每次 `bread()` 都对应 `brelse()`。
2. 每个新分配的间接块地址都正确写回并 `log_write()`。
3. `itrunc()` 中释放顺序正确，不遗漏二级数据块。

#### 2. symlink 跟随与循环

核心风险在 `open()`：

1. 需要在符号链接与普通文件之间正确切换 inode 生命周期（`ilock/iunlockput`）。
2. 需要处理断链（target 不存在）与循环链接。

我采用了深度阈值（10）的方式处理循环近似检测，既满足实验要求，也避免实现复杂的访问集合。

---

### 六、总结

本实验完成了 xv6 文件系统在容量和语义上的两项扩展：

1. 通过 doubly-indirect block 显著提升最大文件大小。
2. 通过 symlink syscall + open 跟随机制补齐软链接能力。

并且在核心验证项上全部通过。

