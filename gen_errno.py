print("#pragma once")
print("#include <unordered_map>")
print("static const std::unordered_map<long, const char*> ERRNO_NAMES = {")


for path in ['/usr/include/asm-generic/errno-base.h' , "/usr/include/asm-generic/errno.h"]:
    with open(path) as f:
        for line in f:
            if line.startswith("#define"):
                parts= line.split()
                if len(parts) >= 3 and parts[1].startswith("E") and parts[2].isdigit():
                    name = parts[1]
                    num = parts[2]
                    print(f'{{{num}, "{name}"}},')
print("};")

