#include "Client.h"

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <stdexcept>

static std::uint64_t parseOkNumber(const std::string& response) {
    std::istringstream input(response);
    std::string status;
    std::uint64_t number;
    input >> status >> number;

    if (!input || status != "OK" || !input.eof()) {
        throw std::runtime_error("Expected OK followed by a number");
    }
    if (response.find_first_of("+-") != std::string::npos) {
        throw std::runtime_error("Expected an unsigned number");
    }
    return number;
}

void Client::run(const std::string& ipAddress, unsigned short port) {
    socket.connect(ipAddress, port);
    std::cout << "Connected to server\n";

    while (true) {
        std::cout << "> ";
        std::string command;
        if (!std::getline(std::cin, command)) {
            command = "exit";
        }

        command.erase(0, command.find_first_not_of(" \t"));
        while (!command.empty() && (command.back() == ' ' || command.back() == '\t')) {
            command.pop_back();
        }

        if (command == "exit" || command == "EXIT") {
            sendMessage(socket, "EXIT");
            if (receiveResponse() != "OK") {
                throw std::runtime_error("Server did not confirm EXIT");
            }
            break;
        }

        try {
            executeCommand(command);
        } catch (const std::filesystem::filesystem_error& error) {
            std::cout << "File error: " << error.what() << '\n';
        }
    }

    std::cout << "Disconnected.\n";
}

void Client::executeCommand(const std::string& line) {
    std::istringstream input(line);
    std::string command;
    std::string argument;

    input >> command;
    input >> std::ws;
    std::getline(input, argument);

    if (command.empty()) {
        return;
    }

    if (line == "help") {
        std::cout << "Available commands:\n";
        std::cout << "  help - show this list\n";
        std::cout << "  upload <path> - send a file to the server\n";
        std::cout << "  download <name> - save a file in downloads/\n";
        std::cout << "  list - show available files and sizes\n";
        std::cout << "  exit - disconnect from the server\n";
    } else if (line == "list" || line == "LIST") {
        listFiles();
    } else if (command == "upload" || command == "UPLOAD") {
        if (argument.empty()) {
            std::cout << "Usage: upload <path>\n";
        } else {
            uploadFile(argument);
        }
    } else if (command == "download" || command == "DOWNLOAD") {
        if (argument.empty()) {
            std::cout << "Usage: download <name>\n";
        } else {
            downloadFile(argument);
        }
    } else if (line.size() > maxMessageSize) {
        std::cout << "Command too long (maximum " << maxMessageSize << " bytes)\n";
    } else {
        sendMessage(socket, line);
        receiveResponse();
    }
}

std::string Client::receiveResponse() {
    const std::string response = receiveMessage(socket);
    std::cout << "Server response: " << response << '\n';
    return response;
}

void Client::uploadFile(const std::string& filePath) {
    const std::filesystem::path path(filePath);
    std::ifstream file(path, std::ios::binary);
    if (!file.is_open()) {
        std::cout << "Cannot open file for reading\n";
        return;
    }

    const std::string fileName = path.filename().u8string();
    const std::uint64_t fileSize = std::filesystem::file_size(path);
    std::cout << "File name: " << fileName << '\n';
    std::cout << "File size: " << fileSize << " bytes\n";

    sendMessage(socket, "UPLOAD " + std::to_string(fileSize) + " " + fileName);
    if (receiveResponse() != "READY") {
        return;
    }

    sendFile(socket, file, fileSize);
    receiveResponse();
}

void Client::downloadFile(const std::string& fileName) {
    if (!isValidFileName(fileName)) {
        std::cout << "Invalid file name. Use a name without a path.\n";
        return;
    }

    std::filesystem::create_directories("downloads/.incoming");
    const auto path = std::filesystem::path("downloads") / std::filesystem::u8path(fileName);
    IncomingFile incomingFile(path);

    const std::string error = incomingFile.open();
    if (!error.empty()) {
        std::cout << error << ": " << path.u8string() << '\n';
        return;
    }

    sendMessage(socket, "DOWNLOAD " + fileName);
    const std::string response = receiveResponse();
    if (response.find("ERROR ") == 0) {
        return;
    }

    const std::uint64_t fileSize = parseOkNumber(response);
    incomingFile.receive(socket, fileSize);
    const std::string result = incomingFile.publish();
    if (result == "SUCCESS") {
        std::cout << "Saved: " << path.u8string() << '\n';
    } else {
        std::cout << result << ": " << path.u8string() << '\n';
    }
}

void Client::listFiles() {
    sendMessage(socket, "LIST");
    const std::string response = receiveMessage(socket);
    if (response.find("ERROR ") == 0) {
        std::cout << "Server response: " << response << '\n';
        return;
    }

    const std::uint64_t count = parseOkNumber(response);
    std::cout << "Available files:\n";
    for (std::uint64_t i = 0; i < count; ++i) {
        std::istringstream message(receiveMessage(socket));
        std::string type;
        std::getline(message, type, ' ');

        FileInfo file;
        if (type != "FILE" || !readFileInfo(message, file)) {
            throw std::runtime_error("Invalid file list entry");
        }
        std::cout << std::left << std::setw(24) << file.name << " " << file.size << " bytes\n";
    }

    std::cout << "Total: " << count << (count == 1 ? " file\n" : " files\n");
}
