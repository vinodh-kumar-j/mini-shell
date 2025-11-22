# 🧩 Mini Shell (msh)

**Author:** Vinodh Kumar J  
**Project Name:** Mini Shell (msh)  
**Domain:** Linux Internals & Systems Programming  

---

## 🧠 Project Overview

**Mini Shell (msh)** is a **custom Unix-like shell** written in **C**.  
It provides a minimal yet functional command-line environment capable of executing commands, handling background jobs, supporting I/O redirection, and managing process control — just like a real Linux shell.

This project demonstrates a deep understanding of **Linux process management**, **signals**, **pipes**, **redirection**, and **job control**.

---

## ⚙️ Features Implemented

| Feature | Description |
|----------|--------------|
| **Custom Prompt (PS1)** | User can set their own shell prompt dynamically (`PS1=vinodh>`). |
| **Command Execution** | Runs all standard Linux commands using `execvp()`. |
| **Pipelines (`|`)** | Executes multi-stage pipelines (e.g., `ls -l | grep txt | wc -l`). |
| **Redirection (`<`, `>`, `>>`)** | Supports input/output/appending redirection for both built-ins and external commands. |
| **Built-in Commands** | Includes `cd`, `pwd`, `echo`, `exit`, `jobs`, `fg`, `bg`. |
| **Background Execution (`&`)** | Executes processes in background and tracks them. |
| **Job Control** | Supports job listing, foreground (`fg`) and background (`bg`) process control. |
| **Signal Handling** | Handles `Ctrl+C` (SIGINT), `Ctrl+Z` (SIGTSTP), and `SIGCHLD` for child cleanup. |
| **Special Variables** | Expands `$?` (last status), `$$` (shell PID), `$SHELL` (path of msh binary). |

---

## 🧰 Technical Implementation

### 🧩 Core Components

| Component | Responsibility |
|------------|----------------|
| **`msh.c`** | Main shell logic – parsing, execution, redirection, job control. |
| **`msh.h`** | Header defining constants, structs, and function prototypes. |
| **`t_job` Linked List** | Tracks background jobs with PGID, state, and command. |

---

### ⚡ Key System Calls Used

- `fork()`, `execvp()` → Command creation and execution  
- `pipe()` → Inter-process communication for pipelines  
- `dup2()` → I/O redirection handling  
- `waitpid()` → Process synchronization and stop/resume detection  
- `setpgid()`, `tcsetpgrp()` → Job control and terminal ownership  
- `signal()` → Signal registration and handling  

---

### 🧩 Signal Management

| Signal | Action in msh |
|---------|----------------|
| **SIGCHLD** | Cleans up terminated background jobs |
| **SIGINT (Ctrl+C)** | Interrupts the running foreground job only |
| **SIGTSTP (Ctrl+Z)** | Stops the current foreground job and moves it to background job list |
| **SIGTTIN / SIGTTOU** | Ignored to avoid shell suspension during terminal I/O control |

---

## 🧪 Example Usage

```bash
msh$ pwd
/home/vinodh

msh$ ls -l | grep .c > list.txt

msh$ echo "Hello Shell" >> log.txt

msh$ sleep 20 &
[1] 13452
msh$ jobs
[1]+ Running  sleep 20 & (pgid=13452)

msh$ fg %1
^Z
[1]+  Stopped   sleep 20
msh$ bg %1
[%job] 13452 resumed in background

msh$ PS1=vinodh>
vinodh> echo $$
14523
vinodh> echo $?
0
vinodh> echo $SHELL
/home/vinodh/projects/minishell/a.out
vinodh> exit
Exiting minishell...
```

---

## 🧠 Internal Architecture

```
        +-----------------------------+
        |         Mini Shell           |
        +-------------+---------------+
                      |
                      v
            +------------------+
            | Input Parser      |
            +------------------+
                      |
                      v
            +------------------+
            | Command Splitter  |
            | (pipe & redirect) |
            +------------------+
                      |
         +------------+------------+
         |                         |
         v                         v
  +---------------+         +-----------------+
  | Built-ins     |         | External Cmds   |
  +---------------+         +-----------------+
         |                         |
         v                         v
  +---------------+         +------------------+
  | Redirection   |         | fork + execvp()  |
  |  via dup2()   |         | + waitpid()      |
  +---------------+         +------------------+
                      |
                      v
            +------------------+
            | Job Management   |
            | (bg, fg, jobs)   |
            +------------------+
```

---

## 🧱 Data Structures

```c
typedef struct s_job {
    pid_t pgid;
    pid_t pid_leader;
    char command[MAX_CMDLINE];
    char state;     // RUNNING / STOPPED
    struct s_job *next;
} t_job;
```

Used for maintaining the **background job list**, enabling features like `jobs`, `fg`, and `bg`.

---

## 🧩 Build & Run

### 🔧 Compile
```bash
gcc msh.c -o msh
```

### ▶️ Run
```bash
./msh
```

### 🧹 Clean
```bash
rm msh
```

---

## 🧠 Learning Outcomes

- Hands-on understanding of **Linux process model**
- Use of **fork, exec, signals, pipes, and job control**
- Deep dive into **terminal control (tcsetpgrp / setpgid)**
- Implementation of **mini-shell architecture**
- Mastery of **low-level I/O redirection** (`dup2`)

---

## 📜 License

This project is for **educational and academic use**.  
Free to use for learning and enhancement with proper attribution.

---

## Author

**Vinodh Kumar J**  
Embedded Systems & Linux Internals Enthusiast  
🌐 [github.com/vinodh-kumar-j](https://github.com/vinodh-kumar-j)
