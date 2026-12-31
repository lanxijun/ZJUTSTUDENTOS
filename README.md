# ZJUTSTUDENTOS
浙江工业大学OS课程设计，仅供学习和参考

出于个人需求只完成了实验二和实验三的任务，如需完成其他任务自行努力吧:)

# 请勿直接复制代码，查重不通过你就完蛋喽~

# 操作系统课程设计操作指南

本文按实验一（环境与启动）、实验二（Shell）、实验三（Pintos Threads）的实际流程编写。课程提交通过 GitLab 和课程判题机完成。

## 1. 搭建 Ubuntu 虚拟机并连接 SSH

搭建虚拟机具体参考 https://blog.csdn.net/qq_62888264/article/details/145102532

1. 在 Windows 安装 VMware Workstation，使用课 Ubuntu 镜像创建 64 位 Linux 虚拟机。本次使用 Ubuntu 18.04.6 LTS。用于编译时可以从 2 个 CPU 核心、4 GB 内存、25 GB 磁盘开始配置。
2. 虚拟机网络选 NAT。在 VMware 的 Ubuntu 控制台登录普通用户，运行下列命令。`hostname -I` 用于查找 Ubuntu 的 IPv4 地址，`systemctl` 应显示 SSH 服务为 `active`。

```bash
cat /etc/os-release
sudo apt update
sudo apt install -y openssh-server git build-essential gcc-multilib binutils \
  clang gdb perl qemu-system-x86
sudo systemctl enable --now ssh
systemctl is-active ssh
hostname -I
command -v gcc make clang gdb perl qemu-system-i386 git
```

如果 `apt update` 失败，优先检查虚拟机联网、系统时间和软件源报错，按配置恢复可用软件源。Ubuntu 里的服务器和依赖安装步骤可参考 [Ubuntu OpenSSH 文档](https://ubuntu.com/server/docs/how-to/security/openssh-server/)。

3. 在 Windows PowerShell 连接虚拟机。SSH连接具体参考https://blog.csdn.net/qq_57903239/article/details/127499784   重启后地址可能改变，以 Ubuntu 控制台显示为准。

本文用户名设置为 'root' ,虚拟IP地址为'192.168.142.129'

```powershell
$vmIp = '192.168.142.129'
Test-NetConnection $vmIp -Port 22
ssh "root@$vmIp"
```

登录后通过 `whoami`、`hostname`、`pwd` 确认当前在 Ubuntu 中。首次连接时核对主机指纹后接受，密码在 SSH 提示处输入。

4. 使用 VS Code 时，安装 Remote - SSH 扩展，在命令面板选择 `Remote-SSH: Connect to Host...`，输入 `root@虚拟机IP`，连接后打开 `/home/root/os/jxc`。如果编辑器提示远端的 `glibc` 或 VS Code Server 版本不兼容，使用 PowerShell 的 SSH 终端运行后续命令，文件可通过 `scp` 或 SFTP 传输。[VS Code Remote - SSH 文档](https://code.visualstudio.com/docs/remote/ssh)


## 2. 拉取课程代码和个人提交仓库

本文在虚拟机的 home/ 下创建 os/ ，课程实验代码均存放在该目录下，以此次判题站分配的个人 GitLab 仓库 aaa 为例

以下命令在 **Ubuntu SSH 终端**运行。已有目录时直接进入对应目录，用 `git status -sb` 查看本地修改，用 `git pull --ff-only` 取得可直接快进的更新。首次克隆用下面的命令。

```bash
mkdir -p "$HOME/os"
cd "$HOME/os"
git clone https://gitlab.etao.net/zjutosd/group0.git group0
git clone https://gitlab.etao.net/zjutosd/student0.git student0
git clone 个人GitLab仓库地址 文件夹名
cd aaa
git remote -v
git status -sb
git branch -vv
```

使用时，把第三条 URL 换成判题站分配的个人 GitLab 仓库。GitLab HTTPS 提示认证时，输入 GitLab 用户名和个人访问令牌。只读拉取可用 `read_repository`，提交需要可推送的 `write_repository`。令牌只在密码提示中输入。[Git 克隆文档](https://git-scm.com/docs/git-clone) · [GitLab HTTPS 令牌用法](https://docs.gitlab.com/user/profile/personal_access_tokens/#use-git-over-https)

这台虚拟机的 `group0` 和 `student0` 原目录由 `root` 持有。如果写入 `build` 时提示权限不足，最简单的办法是在普通用户的主目录下重新克隆课程代码或个人仓库，然后在可写副本编译。用 `ls -ld . ..` 核对目录所有者。后续的 `make` 和 `git` 命令以普通用户运行。

### 个人仓库的目录约定

课程 GitLab 按下图组织。判题构建 [35489](https://osd.etao.net/dashboard/builds/threads-build-35489/) 明确检查 `pintos/src/threads/Makefile` 和 `pintos/src/threads/thread.c`。因此提交实验三时，将 `threads/` 放在 `pintos/src/` 下面，并保留同一源码树里的构建依赖。


```text
aaa/
├── README.md
├── imgs/
├── hw-shell/
│   ├── Makefile
│   ├── shell.c
│   ├── tokenizer.c
│   └── tokenizer.h
└── pintos/
    └── src/
        ├── Makefile.kernel
        ├── Makefile.build
        ├── Make.config
        ├── devices/  lib/  filesys/  tests/  utils/
        ├── threads/
        │   ├── Makefile
        │   └── thread.c
        └── userprog/
```

个人仓库已有上述目录时直接使用。如果个人仓库还没有 `pintos/src`，可从课程模板导出已跟踪的课程代码，补齐空仓库的依赖，再将自己的实现放入对应目录。该命令只用于初始化缺失的源码树。

```bash
cd "$HOME/os/aaa"
if [ ! -e pintos/src ]; then
  mkdir -p pintos
  git -C "$HOME/os/group0" archive HEAD src | tar -xf - -C pintos
fi
```

如果 `group0` 因所有者提示 `dubious ownership`，将命令中的路径换成自己以普通用户克隆的模板副本。`student0/hw-shell` 是实验二的起点，在个人仓库根目录建立 `hw-shell/` 后，将参考文件复制过去并继续实现。

## 3. 编译和运行实验

### 实验一：验证 Pintos 启动链路

在个人仓库的 Threads 目录启动一个短测试。`make` 生成内核和引导程序，测试目标根据当前分支的配置选择 QEMU、构造磁盘和传递内核参数。

```bash
cd "$HOME/os/aaa/pintos/src/threads"
export PATH="$PWD/../utils:$PATH"
make -j4
make -C build FORCE_SIMULATOR=--qemu tests/threads/alarm-multiple.result
cat build/tests/threads/alarm-multiple.result
```

运行日志在 `build/tests/threads/alarm-multiple.output`，模拟器错误在同名 `.errors` 文件。若需要直接观察 QEMU 启动和内核串口输出，可按现有课程配置运行下面的命令。

```bash
cd "$HOME/os/aaa/pintos/src/threads/build"
export PATH="$PWD/../../utils:$PATH"
pintos -v -k -T 60 --qemu --filesys-size=2 -- -q -sched=fifo -f rtkt alarm-multiple
```

上述手动命令用于当前课程版的组合内核。经典独立版用 `run TEST` 和 `-mlfqs`，课程组合版用 `rtkt TEST` 和 `-sched=mlfqs`。换分支时，先通过 `make -n -C build -W kernel.bin tests/threads/alarm-multiple.result` 查看该版本实际要执行的命令。手动调试时可把运行器的超时选项去掉，并添加 `--gdb`，再在另一条 SSH 会话用 GDB 加载符号并连接默认端口 1234。进入 GDB 后，可以先在 `thread_tick` 设断点，再继续执行。

```bash
cd "$HOME/os/aaa/pintos/src/threads"
gdb build/kernel.o
```

```gdb
target remote localhost:1234
break thread_tick
continue
```

工具用法可用 `pintos --help`、`man gdb` 自查。

### 实验二：运行和验证 Shell

```bash
cd "$HOME/os/aaa/hw-shell"
make
./shell
```

在 `./shell` 的提示符下依次输入下列命令。`cat` 应打印两行，`pwd` 应显示当前路径。`exit` 返回 Ubuntu 的 Bash。

```text
pwd
/bin/echo hello > test.txt
echo again >> test.txt
cat < test.txt
cd ..
pwd
exit
```

在交互模式下执行 `sleep 30`，按 Ctrl+C 应中断前台程序，Shell 返回提示符。再执行一次 `sleep 30`，按 Ctrl+Z，输入 `fg`，确认程序可恢复并能用 Ctrl+C 结束。批处理可用 `printf 'pwd\nexit\n' | ./shell`，标准输出应只包含路径。`make: Nothing to be done for 'all'.` 表示目标已经最新，可以直接运行 `./shell`。

如果 `echo hello > test.txt` 提示 `Permission denied`，用 `pwd` 确认是否已通过 `cd ..` 进入只读的父目录。回到自己的工作目录，或在 `/tmp` 下创建测试目录再重试。第一次创建失败后，`cat < test.txt` 会因为文件不存在报错。

### 实验三：运行 Threads 测试

```bash
cd "$HOME/os/aaa/pintos/src/threads"
export PATH="$PWD/../utils:$PATH"
make -j4
make -C build -j4 FORCE_SIMULATOR=--qemu \
  tests/threads/alarm-priority.result \
  tests/threads/priority-preempt.result \
  tests/threads/priority-donate-chain.result \
  tests/threads/priority-condvar.result
```

用课程组合版的测试清单单独跑 Threads，可按下面的命令显式纳入课程版清单里默认未启用的 9 个 MLFQS 用例。命令中的单引号由 Bash 保留 Make 变量，供 GNU Make 展开。`smfs-hierarchy-*` 是公平调度扩展用例，每项运行约 20 万个时钟滴答。原速跑完整套件请预留约半小时或更久，下面给这些扩展用例预留较长的模拟器时限。`check` 完成后，`build/results` 给出每项测试的结果。

```bash
make -C build -j4 FORCE_SIMULATOR=--qemu TIMEOUT=2400 \
  'TESTS=$(sort $(tests/threads_TESTS) $(MLFQS_OUTPUTS:.output=))' check
make -C build 'TESTS=$(sort $(tests/threads_TESTS) $(MLFQS_OUTPUTS:.output=))' grade
```

若只想复查一次 MLFQS 长测试，可在上述 `TESTS=...` 参数后，用 `tests/threads/mlfqs-load-avg.result` 代替 `check`。出错时按顺序看 `.result`、`.errors`、`.output`。例如 `priority-donate-chain` 失败时，结合锁持有者、等待者和有效优先级的变化定位到具体抢占顺序。


## 4. 用 Git 提交到课程 GitLab

1. 确认当前目录是个人仓库 `aaa`，`origin` 指向判题站关联的 GitLab 项目。首次提交前配置作者姓名和邮箱，示例中的值用自己的信息替换。
2. 按实验暂存本次文件。实验二暂存 `hw-shell/`，实验三在已有依赖时暂存 `pintos/src/threads/` 和实际修改的公共文件。实验报告在仓库根目录，图片在同级 `imgs/`，用 `imgs/文件名` 相对引用。初次搭建 `pintos/src` 时，将编译所需的 Makefile、公共源码、测试与工具一同纳入版本管理。
3. 提交前用 `git diff --cached --name-status` 核对文件。课程项目容量上限为 4 MB，提交流程只需要源码、构建文件、报告和必要配图。`build/`、`*.o`、本地可执行文件及评分日志应保持在工作区外或由 `.gitignore` 忽略。

```bash
cd "$HOME/os/aaa"
git remote -v
git config user.name "Your Name"
git config user.email "you@example.com"

# 以下以 Shell 实验为例
git status -sb
git add -- hw-shell/
git diff --cached --name-status
git commit -m "Complete shell lab"
git push -u origin master
git rev-parse HEAD
git ls-remote origin refs/heads/master
```

将最后两条命令显示的提交哈希对照。若远端比本地更新，先运行 `git fetch origin` 和 `git status -sb`，检查差异，合并或变基后再正常推送。当前课程仓库用 `master`，GitHub 归档仓库用 `main`，各自的默认分支可以用 `git ls-remote --symref origin HEAD` 确认。如果从 Windows 复制过运行脚本，提交前用 `git ls-files -s pintos/src/utils/pintos pintos/src/tests/make-grade` 核对文件模式。Linux 上要直接执行的脚本应保留 Git 模式 `100755`，可用 `git update-index --chmod=+x <文件路径>` 在暂存区补齐。

## 5. 运行判题并根据日志修复

1. 登录 [课程判题站](https://osd.etao.net/dashboard/assignments/)，从 Assignments 选择对应实验，核实作业详情中的 Repository 是自己的项目。
2. 在 Builds 中查找刚推送的提交哈希。如果列表未出现新提交，点击本作业的 **RUN AUTOGRADER**。进入该次构建详情，确认 Commit 与 `git rev-parse HEAD` 对应。
3. 等待构建结束。Threads 包含长时间负载采样，耗时可能超过十分钟。展开构建日志，查看具体用例的 `pass`、`FAIL` 和最终汇总。得分、测试记录和提交时间以课程平台为准。
4. 遇到失败时先修复日志中的**第一条实质错误**。在虚拟机用相同测试入口复现，重新提交后检查新构建，最终按该提交的线上测试明细验收。

| 线上现象 | 核对与处理 |
| --- | --- |
| 找不到 `./pintos/src/threads/Makefile` 或 `thread.c` | 从仓库顶层检查路径。Threads 必须位于 `pintos/src/threads/`。 |
| `../Makefile.kernel: No such file or directory` | 补齐 `pintos/src/Makefile.kernel` 及同版本课程依赖。在空目录检出同一提交，再从 `pintos/src/threads` 运行 `make` 验证。 |
| `thread_mlfqs undeclared`、`undefined reference` | 判题机可能把经典测试清单与课程源码混用。对照实际编译和链接命令，核对调度接口、测试入口及链接对象。 |
| `build/results` 不存在 | 先向上找编译、链接或运行器的第一条报错。生成结果文件是成功构建和运行测试后的步骤。 |
| MLFQS 测试在约 181 秒超时 | 阅读 `.output` 确认是仍在采样还是已经卡死。课程长测试含约 180 个虚拟秒的采样和启动时间。本仓库在 `pintos/src/Makefile.build` 给三项采样测试设了 240 秒上限。 |
| `make grade` 通过，线上有失败 | 对照提交哈希、源码布局、编译选项和测试清单。用干净检出复测同一个用例，再推送修复。 |

### 提交前的最后检查

- 从目标仓库根目录能找到判题机明确要求的源码和 Makefile。
- 本地至少跑过对应实验的短测试，修复过的用例已复测。
- 远端分支包含本次提交，判题页面显示同一个提交哈希。
- 线上用例逐项通过。报告引用相对路径，只保留设计说明和必要配图。

