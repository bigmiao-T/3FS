/**
 * USRBIO High-Performance File Reading Example
 *
 * This example demonstrates how to use the USRBIO API for high-performance
 * file reading with zero-copy operations. USRBIO uses shared memory (Iov)
 * and I/O rings (Ior) to achieve better performance than standard FUSE operations.
 *
 * Key concepts:
 * - Iov: Shared memory buffer for zero-copy I/O
 * - Ior: I/O ring for batching and submitting requests
 * - File descriptor registration for USRBIO operations
 */

#include <stdio.h>
#include <stdlib.h>
#include <fcntl.h>
#include <unistd.h>
#include <string.h>
#include <sys/stat.h>
#include <hf3fs_usrbio.h>

#define NUM_IOS 16              // Number of concurrent I/O operations
#define BLOCK_SIZE (4 << 20)    // 4MB per I/O block

void print_usage(const char* prog_name) {
    fprintf(stderr, "Usage: %s <mount_point> <file_path>\n", prog_name);
    fprintf(stderr, "Example: %s /hf3fs-cluster /path/to/file.bin\n", prog_name);
}

int main(int argc, char* argv[]) {
    if (argc != 3) {
        print_usage(argv[0]);
        return 1;
    }

    const char* mount_point = argv[1];
    const char* file_path = argv[2];

    printf("USRBIO File Reading Example\n");
    printf("===========================\n");
    printf("Mount point: %s\n", mount_point);
    printf("File path: %s\n\n", file_path);

    // Step 1: Open the file
    printf("Step 1: Opening file...\n");
    int fd = open(file_path, O_RDONLY);
    if (fd < 0) {
        perror("Failed to open file");
        return 1;
    }

    // Get file size
    struct stat st;
    if (fstat(fd, &st) != 0) {
        perror("Failed to get file stats");
        close(fd);
        return 1;
    }
    printf("File size: %ld bytes\n", st.st_size);

    // Step 2: Create I/O ring (Ior)
    printf("\nStep 2: Creating I/O ring...\n");
    struct hf3fs_ior ior;
    int ret = hf3fs_iorcreate4(&ior, mount_point, NUM_IOS,
                               true,  // for_read = true
                               0,     // io_depth = 0 (no batching control)
                               0,     // timeout = 0
                               -1,    // numa = -1 (current NUMA node)
                               0);    // flags = 0
    if (ret != 0) {
        fprintf(stderr, "Failed to create I/O ring: %s\n", strerror(-ret));
        close(fd);
        return 1;
    }
    printf("I/O ring created with %d entries\n", NUM_IOS);

    // Step 3: Create shared memory buffer (Iov)
    printf("\nStep 3: Creating shared memory buffer...\n");
    struct hf3fs_iov iov;
    size_t iov_size = NUM_IOS * BLOCK_SIZE;
    ret = hf3fs_iovcreate(&iov, mount_point, iov_size,
                          0,    // block_size = 0 (single large buffer)
                          -1);  // numa = -1 (current NUMA node)
    if (ret != 0) {
        fprintf(stderr, "Failed to create shared memory buffer: %s\n", strerror(-ret));
        hf3fs_iordestroy(&ior);
        close(fd);
        return 1;
    }
    printf("Shared memory buffer created: %zu MB\n", iov_size / (1024 * 1024));

    // Step 4: Register file descriptor
    printf("\nStep 4: Registering file descriptor...\n");
    ret = hf3fs_reg_fd(fd, 0);
    if (ret > 0) {
        fprintf(stderr, "Failed to register fd: %s\n", strerror(ret));
        hf3fs_iovdestroy(&iov);
        hf3fs_iordestroy(&ior);
        close(fd);
        return 1;
    }
    printf("File descriptor registered\n");

    // Step 5: Submit read requests
    printf("\nStep 5: Submitting read requests...\n");
    off_t file_offset = 0;
    size_t total_bytes_to_read = st.st_size;
    int num_requests = 0;

    while (file_offset < st.st_size && num_requests < NUM_IOS) {
        size_t read_size = BLOCK_SIZE;
        if (file_offset + read_size > st.st_size) {
            read_size = st.st_size - file_offset;
        }

        void* buffer_ptr = (char*)iov.base + (num_requests * BLOCK_SIZE);

        ret = hf3fs_prep_io(&ior, &iov,
                           true,         // read operation
                           buffer_ptr,   // buffer in shared memory
                           fd,           // file descriptor
                           file_offset,  // offset in file
                           read_size,    // bytes to read
                           (void*)(long)num_requests);  // userdata (request index)

        if (ret < 0) {
            fprintf(stderr, "Failed to prepare I/O request: %s\n", strerror(-ret));
            break;
        }

        file_offset += read_size;
        num_requests++;
    }
    printf("Prepared %d read requests\n", num_requests);

    // Step 6: Submit I/O operations
    printf("\nStep 6: Submitting I/O operations...\n");
    ret = hf3fs_submit_ios(&ior);
    if (ret != 0) {
        fprintf(stderr, "Failed to submit I/O operations: %s\n", strerror(-ret));
        hf3fs_dereg_fd(fd);
        hf3fs_iovdestroy(&iov);
        hf3fs_iordestroy(&ior);
        close(fd);
        return 1;
    }
    printf("I/O operations submitted\n");

    // Step 7: Wait for completion
    printf("\nStep 7: Waiting for I/O completion...\n");
    struct hf3fs_cqe cqes[NUM_IOS];
    ret = hf3fs_wait_for_ios(&ior, cqes, NUM_IOS, num_requests, NULL);
    if (ret < 0) {
        fprintf(stderr, "Failed to wait for I/O completion: %s\n", strerror(-ret));
        hf3fs_dereg_fd(fd);
        hf3fs_iovdestroy(&iov);
        hf3fs_iordestroy(&ior);
        close(fd);
        return 1;
    }

    printf("Completed %d I/O operations\n", ret);

    // Step 8: Process results
    printf("\nStep 8: Processing results...\n");
    size_t total_bytes_read = 0;
    for (int i = 0; i < ret; i++) {
        if (cqes[i].result < 0) {
            fprintf(stderr, "I/O operation %d failed: %s\n",
                   i, strerror(-cqes[i].result));
        } else {
            total_bytes_read += cqes[i].result;
            printf("Request %ld: read %d bytes\n",
                   (long)cqes[i].userdata, cqes[i].result);
        }
    }

    printf("\n===========================\n");
    printf("Total bytes read: %zu\n", total_bytes_read);
    printf("File size: %ld\n", st.st_size);
    printf("Read completion: %.2f%%\n",
           (total_bytes_read * 100.0) / st.st_size);

    // Step 9: Cleanup
    printf("\nStep 9: Cleaning up...\n");
    hf3fs_dereg_fd(fd);
    close(fd);
    hf3fs_iovdestroy(&iov);
    hf3fs_iordestroy(&ior);
    printf("Cleanup complete\n");

    printf("\nUSRBIO file reading completed successfully!\n");
    return 0;
}
