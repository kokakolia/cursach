#include "Common.h"

#include <ws2tcpip.h>
#include <windows.h>

#include <cctype>
#include <cerrno>
#include <cstdio>
#include <iostream>
#include <stdexcept>
#include <system_error>

static void throwSocketError(std::string operation) {
    const int error = WSAGetLastError();
    throw std::runtime_error(operation + " error: " + std::to_string(error));
}

static sockaddr_in makeAddress(const std::string& ipAddress, unsigned short port) {
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(port);

    const int result = inet_pton(AF_INET, ipAddress.c_str(), &address.sin_addr);
    if (result != 1) {
        throw std::runtime_error("Invalid IPv4 address: " + ipAddress);
    }

    return address;
}

WinsockContext::WinsockContext() {
    WSADATA data{};
    const int result = WSAStartup(MAKEWORD(2, 2), &data);
    if (result != 0) {
        throw std::runtime_error("WSAStartup error: " + std::to_string(result));
    }
}

WinsockContext::~WinsockContext() {
    WSACleanup();
}

Socket::Socket()
    : socketHandle(::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP)) {
    if (socketHandle == INVALID_SOCKET) {
        throwSocketError("socket");
    }
}

Socket::Socket(SOCKET handle)
    : socketHandle(handle) {
}

Socket::Socket(Socket&& other) noexcept
    : socketHandle(other.socketHandle) {
    other.socketHandle = INVALID_SOCKET;
}

Socket::~Socket() {
    if (socketHandle != INVALID_SOCKET) {
        closesocket(socketHandle);
    }
}

void Socket::bind(const std::string& ipAddress, unsigned short port) {
    const sockaddr_in address = makeAddress(ipAddress, port);
    const int result = ::bind(
        socketHandle,
        (const sockaddr*)&address,
        sizeof(address)
    );

    if (result == SOCKET_ERROR) {
        throwSocketError("bind");
    }
}

void Socket::listen() {
    const int result = ::listen(socketHandle, SOMAXCONN);
    if (result == SOCKET_ERROR) {
        throwSocketError("listen");
    }
}

Socket Socket::accept() const {
    const SOCKET clientHandle = ::accept(socketHandle, nullptr, nullptr);
    if (clientHandle == INVALID_SOCKET) {
        throwSocketError("accept");
    }

    return Socket(clientHandle);
}

void Socket::connect(const std::string& ipAddress, unsigned short port) {
    const sockaddr_in address = makeAddress(ipAddress, port);
    const int result = ::connect(
        socketHandle,
        (const sockaddr*)&address,
        sizeof(address)
    );

    if (result == SOCKET_ERROR) {
        throwSocketError("connect");
    }
}

void Socket::sendAll(const char* data, int size) {
    int sent = 0;
    while (sent < size) {
        const int result = ::send(socketHandle, data + sent, size - sent, 0);
        if (result == SOCKET_ERROR) {
            throwSocketError("send");
        }
        if (result == 0) {
            throw std::runtime_error("No bytes sent");
        }

        sent += result;
    }
}

void Socket::receiveAll(char* data, int size) {
    int received = 0;
    while (received < size) {
        const int result = ::recv(socketHandle, data + received, size - received, 0);
        if (result == SOCKET_ERROR) {
            throwSocketError("recv");
        }
        if (result == 0) {
            throw std::runtime_error("Connection closed before all bytes arrived");
        }

        received += result;
    }
}

void sendMessage(Socket& socket, const std::string& text) {
    if (text.size() > maxMessageSize) {
        throw std::runtime_error("Message too long");
    }

    const std::string message = text + '\n';
    socket.sendAll(message.c_str(), static_cast<int>(message.size()));
}

std::string receiveMessage(Socket& socket) {
    std::string message;
    while (true) {
        char symbol;
        socket.receiveAll(&symbol, 1);
        if (symbol == '\n') {
            return message;
        }
        if (message.size() >= maxMessageSize) {
            throw std::runtime_error("Message too long");
        }
        message += symbol;
    }
}

bool readFileInfo(std::istringstream& message, FileInfo& file) {
    message >> file.size;
    if (!message || message.get() != ' ') {
        return false;
    }

    std::getline(message, file.name);
    return !file.name.empty();
}

constexpr int bufferSize = 4096;

bool isValidFileName(const std::string& fileName) {
    if (fileName.empty() || fileName.find_first_of("\\/:*?\"<>|") != std::string::npos ||
        fileName.back() == '.' || fileName.back() == ' ') {
        return false;
    }
    std::string name;
    for (unsigned char symbol : fileName) {
        if (symbol < 32) {
            return false;
        }
        name += std::toupper(symbol);
    }

    if (name == ".INCOMING") {
        return false;
    }
    name = name.substr(0, name.find('.'));
    while (!name.empty() && name.back() == ' ') {
        name.pop_back();
    }
    const char* reservedNames[] = {
        "CON", "NUL", "AUX", "PRN", "CONIN$", "CONOUT$",
        "COM1", "COM2", "COM3", "COM4", "COM5", "COM6", "COM7", "COM8", "COM9",
        "LPT1", "LPT2", "LPT3", "LPT4", "LPT5", "LPT6", "LPT7", "LPT8", "LPT9"
    };
    for (const char* reserved : reservedNames) {
        if (name == reserved) {
            return false;
        }
    }
    return true;
}

static int nextBlockSize(std::uint64_t remaining) {
    if (remaining < bufferSize) {
        return static_cast<int>(remaining);
    }
    return bufferSize;
}

void sendFile(Socket& socket, std::ifstream& file, std::uint64_t remaining) {
    char buffer[bufferSize];
    while (remaining > 0) {
        const int blockSize = nextBlockSize(remaining);
        file.read(buffer, blockSize);
        if (file.gcount() != blockSize) {
            throw std::runtime_error("Cannot read the entire file");
        }

        socket.sendAll(buffer, blockSize);
        remaining -= blockSize;
    }
}

void receiveFile(Socket& socket, std::ofstream& file, std::uint64_t remaining) {
    char buffer[bufferSize];
    while (remaining > 0) {
        const int blockSize = nextBlockSize(remaining);
        socket.receiveAll(buffer, blockSize);
        file.write(buffer, blockSize);
        if (!file) {
            throw std::runtime_error("Cannot write file");
        }

        remaining -= blockSize;
    }
}

IncomingFile::IncomingFile(const std::filesystem::path& path)
    : finalPath(path), tempPath(path.parent_path() / ".incoming" / path.filename()) {
}

std::string IncomingFile::open() {
    if (std::filesystem::is_symlink(finalPath) || std::filesystem::exists(finalPath)) {
        return "ERROR EXISTS";
    }

    std::FILE* tempFile = _wfopen(tempPath.c_str(), L"wbx");
    if (!tempFile) {
        return errno == EEXIST ? "ERROR BUSY" : "ERROR IO_ERROR";
    }
    std::fclose(tempFile);
    hasTempFile = true;

    file.open(tempPath, std::ios::binary);
    if (!file.is_open()) {
        return "ERROR IO_ERROR";
    }
    return "";
}

void IncomingFile::receive(Socket& socket, std::uint64_t fileSize) {
    receiveFile(socket, file, fileSize);
    file.close();
}

std::string IncomingFile::publish() {
    if (!file) {
        return "ERROR IO_ERROR";
    }

    if (!MoveFileW(tempPath.c_str(), finalPath.c_str())) {
        const DWORD error = GetLastError();
        if (error == ERROR_ALREADY_EXISTS || error == ERROR_FILE_EXISTS) {
            return "ERROR EXISTS";
        }
        return "ERROR IO_ERROR";
    }

    hasTempFile = false;
    return "SUCCESS";
}

IncomingFile::~IncomingFile() {
    if (!hasTempFile) {
        return;
    }
    if (file.is_open()) {
        file.close();
    }

    std::error_code error;
    std::filesystem::remove(tempPath, error);
    if (error) {
        std::cerr << "Cannot remove partial file: " << error.message() << '\n';
    }
}
