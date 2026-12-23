#include "Server.h"

#include <algorithm>
#include <chrono>
#include <exception>
#include <fstream>
#include <iostream>
#include <thread>
#include <utility>
#include <vector>

static void logMessage(const std::string& message) {
    static std::mutex logMutex;
    std::lock_guard<std::mutex> lock(logMutex);
    std::cout << '[' << std::this_thread::get_id() << "] " << message << std::endl;
}

void Server::run(const std::string& ipAddress, unsigned short port) {
    std::filesystem::create_directory(storagePath);
    std::filesystem::create_directory(storagePath / ".incoming");

    listeningSocket.bind(ipAddress, port);
    listeningSocket.listen();
    std::cout << "Listening on " << ipAddress << ':' << port << std::endl;

    while (true) {
        try {
            Socket clientSocket = listeningSocket.accept();
            std::thread worker(&Server::clientSession, this, std::move(clientSocket));
            worker.detach();
        } catch (const std::exception& error) {
            logMessage(std::string("Cannot start session: ") + error.what());
            std::this_thread::sleep_for(std::chrono::seconds(1));
        }
    }
}

void Server::clientSession(Socket socket) {
    logMessage("Client accepted");
    try {
        handleClient(socket);
    } catch (const std::exception& error) {
        logMessage(std::string("Session error: ") + error.what());
    }
    logMessage("Client disconnected");
}

void Server::handleClient(Socket& socket) {
    while (true) {
        const std::string command = receiveMessage(socket);
        logMessage("Received: " + command);
        if (command == "EXIT") {
            sendMessage(socket, "OK");
            return;
        }

        std::istringstream request(command);
        std::string action;
        std::getline(request, action, ' ');

        try {
            if (action == "UPLOAD") {
                handleUpload(socket, request);
            } else if (action == "DOWNLOAD") {
                handleDownload(socket, request);
            } else if (command == "LIST") {
                handleList(socket);
            } else {
                sendMessage(socket, "ERROR UNKNOWN_COMMAND");
            }
        } catch (const std::filesystem::filesystem_error& error) {
            logMessage(std::string("File error: ") + error.what());
            sendMessage(socket, "ERROR IO_ERROR");
        }
    }
}

void Server::handleUpload(Socket& socket, std::istringstream& request) {
    FileInfo info;
    if (!readFileInfo(request, info)) {
        sendMessage(socket, "ERROR BAD_REQUEST");
        return;
    }
    if (!isValidFileName(info.name)) {
        sendMessage(socket, "ERROR INVALID_NAME");
        return;
    }

    IncomingFile incomingFile(storagePath / std::filesystem::u8path(info.name));
    std::string error;
    {
        std::lock_guard<std::mutex> lock(storageMutex);
        error = incomingFile.open();
    }
    if (!error.empty()) {
        sendMessage(socket, error);
        return;
    }

    sendMessage(socket, "READY");
    incomingFile.receive(socket, info.size);

    std::string result;
    {
        std::lock_guard<std::mutex> lock(storageMutex);
        result = incomingFile.publish();
    }
    if (result == "SUCCESS") {
        logMessage("Saved: " + info.name);
    }
    sendMessage(socket, result);
}

void Server::handleDownload(Socket& socket, std::istringstream& request) {
    std::string fileName;
    std::getline(request, fileName);
    if (!isValidFileName(fileName)) {
        sendMessage(socket, "ERROR INVALID_NAME");
        return;
    }

    const auto path = storagePath / std::filesystem::u8path(fileName);
    if (std::filesystem::is_symlink(path) || !std::filesystem::is_regular_file(path)) {
        sendMessage(socket, "ERROR NOT_FOUND");
        return;
    }

    std::ifstream file(path, std::ios::binary);
    if (!file.is_open()) {
        sendMessage(socket, "ERROR IO_ERROR");
        return;
    }

    const std::uint64_t fileSize = std::filesystem::file_size(path);
    sendMessage(socket, "OK " + std::to_string(fileSize));
    sendFile(socket, file, fileSize);
    logMessage("Sent: " + fileName + " (" + std::to_string(fileSize) + " bytes)");
}

void Server::handleList(Socket& socket) {
    std::vector<FileInfo> files;
    {
        std::lock_guard<std::mutex> lock(storageMutex);
        for (const auto& entry : std::filesystem::directory_iterator(storagePath)) {
            if (entry.is_symlink() || !entry.is_regular_file()) {
                continue;
            }

            const std::string name = entry.path().filename().u8string();
            if (isValidFileName(name)) {
                files.push_back({name, entry.file_size()});
            }
        }
    }

    std::sort(files.begin(), files.end(), [](const FileInfo& left, const FileInfo& right) {
        return left.name < right.name;
    });

    sendMessage(socket, "OK " + std::to_string(files.size()));
    for (const FileInfo& file : files) {
        sendMessage(socket, "FILE " + std::to_string(file.size) + " " + file.name);
    }
}
