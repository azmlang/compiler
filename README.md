# Alakazam (AZM) Compiler 
Alakazam is higher level assembly-like language that's designed to feel just like writing actual Assembly without most of the annoying parts, while taking away almost no actual control (e.g. register management). It targets 32-bit x86 Netwide Assembly, and the output is meant to be linked to [SMGK (Simple Multi-processing Graphics Kernel)](https://github.com/eshaan312/smgk).

# The Problem
What kind of type system would you use if you only had a limited number of variables? Alakazam tackles this with a sort-of reverse flow typing system that allows the type to expand and contract based on casting and conditional branches.

# How it Works
![Flowchart](https://github.com/eshaan312/abstram/blob/main/flowchart.png?raw=true)

# Tech Stack
This project is built using C++26. It targets x86 32-bit Netwide Assembly and assumes that the output will be run on a KVM like Qemu.

# How to Run
I heavily rely on C++ preprocessor features that are not present in MSVC. Please compile this program using the latest versions of Clang or GCC on Linux if possible.
- Clone the repo with `git clone https://github.com/azmlang/compiler`
- Enter the project root
- Run `make`
- Run `build/main src/azm/combined_test.azm`
- Feel free to mess around with the language, but keep in mind it's still pretty delicate and might break easily

# Roadmap
- [x] Lexer
- [x] Parser
- [x] YMM/ZMM support via & (Schedule)
- [x] Static type checker
- [x] Dynamic type checker
- [x] Code generator
- [x] General register support
- [x] XMM register support
- [x] Basic SIMD support
- [x] Basic runtime 
- [ ] Optimized register allocator
- [ ] IR
- [ ] Package manager
- [ ] Launcher
- [ ] Metaprogramming
- [ ] Multiprocessing loops
- [ ] Standard library

# Demo
[The Video](https://github.com/eshaan312/video/blob/main/video.mp4)

# Performance
Although this language is super low-level, it is currently not very optimized (register allocation in expressions were too annoying, and since it's just a school project I decided to just pipe everything through memory). Be aware of that if you try to use it haha.
