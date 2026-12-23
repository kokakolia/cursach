#include "Server.h"

#include <exception>
#include <iostream>

int main() {
    try {
        WinsockContext winsock;
        Server server;
        server.run("127.0.0.1", 5000);
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "Server error: " << error.what() << '\n';
        return 1;
    }
}
