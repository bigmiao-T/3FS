/**
 * Basic File Reading Example
 *
 * This example demonstrates how to read a file using the hf3fs client API.
 * It shows the basic workflow of:
 * 1. Creating a client connection
 * 2. Opening a file
 * 3. Reading file content
 * 4. Closing the file
 */

#include <iostream>
#include <memory>
#include <vector>
#include <cstring>
#include "hf3fs.h"

using namespace hf3fs::lib;

int main(int argc, char* argv[]) {
    if (argc != 4) {
        std::cerr << "Usage: " << argv[0] << " <mount_name> <token> <file_path>" << std::endl;
        std::cerr << "Example: " << argv[0] << " /hf3fs-cluster my-token /path/to/file.txt" << std::endl;
        return 1;
    }

    const char* mount_name = argv[1];
    const char* token = argv[2];
    const char* file_path = argv[3];

    // Step 1: Create a client instance
    std::cout << "Creating client for mount: " << mount_name << std::endl;
    auto client_result = IClient::newClient(mount_name, token);
    if (!client_result) {
        std::cerr << "Failed to create client: " << client_result.error().second << std::endl;
        return 1;
    }
    auto client = client_result.value();
    std::cout << "Client created successfully" << std::endl;

    // Step 2: Open the file for reading
    std::cout << "Opening file: " << file_path << std::endl;
    auto fd_result = client->open(file_path, O_RDONLY);
    if (!fd_result) {
        std::cerr << "Failed to open file: " << fd_result.error().second << std::endl;
        return 1;
    }
    int fd = fd_result.value();
    std::cout << "File opened successfully (fd: " << fd << ")" << std::endl;

    // Step 3: Get file size using fstat
    struct stat file_stat;
    auto stat_result = client->fstat(fd, &file_stat);
    if (!stat_result) {
        std::cerr << "Failed to get file stats: " << stat_result.error().second << std::endl;
        client->close(fd);
        return 1;
    }
    std::cout << "File size: " << file_stat.st_size << " bytes" << std::endl;

    // Step 4: Read the entire file
    const size_t buffer_size = 4096; // Read in 4KB chunks
    std::vector<char> buffer(buffer_size);
    size_t total_bytes_read = 0;

    std::cout << "\nReading file content:" << std::endl;
    std::cout << "----------------------------------------" << std::endl;

    while (total_bytes_read < static_cast<size_t>(file_stat.st_size)) {
        auto read_result = client->read(fd, buffer.data(), buffer_size);
        if (!read_result) {
            std::cerr << "Failed to read file: " << read_result.error().second << std::endl;
            client->close(fd);
            return 1;
        }

        size_t bytes_read = read_result.value();
        if (bytes_read == 0) {
            break; // End of file
        }

        // Output the content (assuming text file)
        std::cout.write(buffer.data(), bytes_read);
        total_bytes_read += bytes_read;
    }

    std::cout << "\n----------------------------------------" << std::endl;
    std::cout << "Total bytes read: " << total_bytes_read << std::endl;

    // Step 5: Close the file
    auto close_result = client->close(fd);
    if (!close_result) {
        std::cerr << "Warning: Failed to close file: " << close_result.error().second << std::endl;
    } else {
        std::cout << "File closed successfully" << std::endl;
    }

    return 0;
}
