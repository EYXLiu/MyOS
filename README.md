# Custom OS
Tech Stack: C, possibly C++, Assembly, Make, Qemu, GDB, Bochs, Bash

## Features
- **Core Systems**
  - [x] Bootloader 
  - [x] GDT 
  - [x] IDT 
  - [x] ISR 
  - [x] IRQ 
  - [x] Basic Interrupt handling 
  - [x] i686 I/O
  - [x] PCI
- **Memory**  
  - [x] Paging
  - [x] Memory allocation 
  - [x] Strings (in memory)
- **Standard Library**
  - [x] stdio.h 
  - [x] string.h 
  - [x] memory.h  
- **Debugging**
  - [x] Logging 
  - [x] Kernel Panic Handler
- **Drivers**
  - [x] IDE
  - [x] RTL8139
  - [x] GPU
- **File System**
  - [x] Unix -like File System
    - [x] Inodes
    - [x] Directories
    - [x] File Descriptor Table
    - [x] File read/write
    - [ ] Hard links
  - [x] Hard drive read/write  
  - [x] MCopy from external files 
- **Shell**
  - [x] Shell parsing 
  - Shell commands 
    - [x] help 
    - [x] froggo 
    - [x] clear 
    - [x] echo 
    - [x] cat  
    - [x] mkdir 
    - [x] rmdir 
    - [x] mkfile
    - [x] rmfile
    - [x] ls
    - [x] pwd
    - [x] time
    - [x] ping
    - [x] dns
    - [ ] curl
- **Networking**
  - [x] Ethernet
  - [x] ARP
  - [x] IPv4
  - [x] ICMP
  - [x] UDP
  - [x] TCP
  - [ ] DHCP (put off for now)
  - [x] DNS
  - [x] HTTP (curl)
  - [ ] TLS/HTTPS
  - [ ] Socket API (most of the parts are working just need a wrapper)
  - [ ] SSH (?) hard
- **Multitasking**
  - [ ] Tasks
  - [ ] Kernel Stacks
  - [ ] Context Switching
  - [ ] Scheduler
  - [ ] Timer Interrupts
  - [ ] Sychronization
  - [ ] Multithreading
  - [ ] Mutex/Semaphore/Conditionals
- **Graphics**
  - [ ] VBE Mode (Need to fix)
  - [ ] Framebuffer
  - [ ] Graphics
- **User Mode**
  - [ ] TSS
  - [ ] Ring 3
  - [ ] System calls
  - [ ] User/kernel memory protection
  - [ ] ELF loader
  - [ ] User applications
- **Emulators**
  - [x] QEMU
  - [ ] GDB (need to change from .img to .elf)
  - [ ] Bochs


## QEMU Commands
- `option control 2` for Monitor console <br/>
  - `xp /128bx 0x7e00` to check buffer <br/>
- `option control 1` to switch back <br/>
- `cmd a` then `ctrl c` to exit from terminal <br/> 

## To compile for MacOS
#### Requirements <br/>
- i686.elf-gcc
- NASM
- QEMU
- gdb
#### To compile <br/>
```
make
make run
```
To test (in gdb) <br/>
```
make debug
```

## commands for gdb
```
info registers
print $register
set $register
stepi
nexti
continue
break *0x7c00
```

## How I got started 
[OSDev Wiki](https://wiki.osdev.org/Expanded_Main_Page) <br/>
[x86 Assembly](https://www.felixcloutier.com/x86/) <br/>
[Daedalus Playlist](https://www.youtube.com/playlist?list=PLm3B56ql_akNcvH8vvJRYOc7TbYhRs19M) <br/>
[Nanobyte Playlist](https://www.youtube.com/playlist?list=PLFjM7v6KGMpiH2G-kT781ByCNC_0pKpPN) <br/>
