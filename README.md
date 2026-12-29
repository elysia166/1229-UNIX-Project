UNIX大作业：基于 Linux 的多模式 TCP 并发通信服务器（C++）

1. 简介
本项目使用 C++17、Linux Socket API 和 POSIX 进程接口实现三种 TCP 服务模式：
- `sync`：阻塞式 TCP + 固定线程池；
- `select`：基于 `select()` 的 I/O 多路复用；
- `process`：固定数量工作子进程组成的进程池，父进程通过 Unix 域套接字和 `SCM_RIGHTS` 传递已接收的客户端文件描述符。

线程池使用 `std::mutex` 和 `std::condition_variable`；连接池使用互斥锁保护连接登记表。服务器支持处理延迟模拟，线程池模式还设置了 60 秒接收超时，用于清理长期空闲连接。

2. 环境依赖
Ubuntu / WSL2 Ubuntu，g++（支持 C++17）、make。
可选终端界面依赖：`libncurses-dev`、`pkg-config`。

```bash
sudo apt update
sudo apt install -y g++ make
可选：启用 ncurses 终端管理界面
sudo apt install -y libncurses-dev pkg-config
```

3. 编译
进入解压后的项目目录：
```bash
make
```
启用 ncurses 管理界面版本：
```bash
make ncurses
```
若系统未安装 ncurses，普通 `make` 仍可正常编译；`--ui` 在普通版本中会提示需要重新安装依赖并执行 `make ncurses`。

4. 运行
线程池同步服务器（默认端口 9090，4 个工作线程）：
```bash
./server --mode sync --port 9090 --workers 4
```
启用 ncurses 终端界面：
```bash
./server --mode sync --port 9090 --workers 4 --ui
```
select 多路复用服务器：
```bash
./server --mode select --port 9090 --delay 100
```
多进程服务器（4 个工作子进程）：
```bash
./server --mode process --port 9090 --workers 4
```
客户端（另开一个 Ubuntu 终端）：
```bash
./server --client 127.0.0.1 --port 9090
```
客户端输入普通文本并回车即可发送；输入 `/quit` 退出。按 `Ctrl+C` 停止服务器。


