#include "Client.h"

#include <exception>
#include <iostream>

int main() {
    try {
        WinsockContext winsock;
        Client client;
        client.run("127.0.0.1", 5000);
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "Client error: " << error.what() << '\n';
        return 1;
    }
}
