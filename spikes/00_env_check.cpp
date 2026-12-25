#include <any>
#include <iostream>
#include <string_view>
#include <unistd.h>

int main() {
    std::string_view name = "ReactorNet";
    std::any standard = 17;

    std::cout << "Hello " << name
              << "! C++" << std::any_cast<int>(standard)
              << " environment is ready. (PID=" << getpid() << ")\n";
    return 0;
}