#pragma once

#include <winsock2.h>

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

class WinsockContext {
public:
    WinsockContext();
    ~WinsockContext();

    WinsockContext(const WinsockContext&) = delete;
    WinsockContext& operator=(const WinsockContext&) = delete;
};

class Socket {
public:
    Socket();
    ~Socket();

    Socket(const Socket&) = delete;
    Socket& operator=(const Socket&) = delete;
    Socket(Socket&& other) noexcept;

    void bind(const std::string& ipAddress, unsigned short port);
    void listen();
    Socket accept() const;
    void connect(const std::string& ipAddress, unsigned short port);

    void sendAll(const char* data, int size);
    void receiveAll(char* data, int size);

private:
    explicit Socket(SOCKET handle);

    SOCKET socketHandle;
};

struct FileInfo {
    std::string name;
    std::uint64_t size;
};

constexpr int maxMessageSize = 4096;

void sendMessage(Socket& socket, const std::string& text);
std::string receiveMessage(Socket& socket);
bool readFileInfo(std::istringstream& message, FileInfo& file);

bool isValidFileName(const std::string& fileName);

void sendFile(Socket& socket, std::ifstream& file, std::uint64_t remaining);
void receiveFile(Socket& socket, std::ofstream& file, std::uint64_t remaining);

class IncomingFile {
public:
    explicit IncomingFile(const std::filesystem::path& path);
    ~IncomingFile();

    std::string open();
    void receive(Socket& socket, std::uint64_t fileSize);
    std::string publish();

private:
    std::filesystem::path finalPath;
    std::filesystem::path tempPath;
    std::ofstream file;
    bool hasTempFile = false;
};
