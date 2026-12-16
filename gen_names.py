print("#pragma once")
print("#include <unordered_map>")
print("static const std::unordered_map<long, const char*> SYSCALL_NAMES = {")


with open('/usr/include/asm/unistd_64.h') as f:
    for line in f:
        if line.startswith("#define __NR_"):
            parts= line.split()
            name = parts[1][5:]
            num = parts[2]
            print(f'{{{num}, "{name}"}},')
print("};")


