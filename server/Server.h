#pragma once

#include "Common.h"

#include <filesystem>
#include <mutex>
#include <sstream>
#include <string>

class Server {
public:
    void run(const std::string& ipAddress, unsigned short port);

private:
    Socket listeningSocket;
    const std::filesystem::path storagePath = "storage";
    std::mutex storageMutex;

    void clientSession(Socket socket);
    void handleClient(Socket& socket);
    void handleUpload(Socket& socket, std::istringstream& request);
    void handleDownload(Socket& socket, std::istringstream& request);
    void handleList(Socket& socket);
};
