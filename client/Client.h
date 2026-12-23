#pragma once

#include "Common.h"

#include <string>

class Client {
public:
    void run(const std::string& ipAddress, unsigned short port);

private:
    Socket socket;

    std::string receiveResponse();
    void uploadFile(const std::string& filePath);
    void downloadFile(const std::string& fileName);
    void listFiles();
    void executeCommand(const std::string& line);
};
