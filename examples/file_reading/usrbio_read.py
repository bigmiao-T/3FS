#!/usr/bin/env python3
"""
USRBIO High-Performance File Reading Example (Python)

This example demonstrates how to use the Python USRBIO API for
high-performance file reading with zero-copy operations.

Key concepts:
- make_iovec: Create shared memory buffer for zero-copy I/O
- make_ioring: Create I/O ring for batching requests
- register_fd: Register file descriptor for USRBIO operations
- prepare/submit/wait: Asynchronous I/O workflow

Requirements:
- hf3fs_fuse Python module
- 3FS mounted at the specified mount point
"""

import sys
import os
from multiprocessing.shared_memory import SharedMemory
from hf3fs_fuse.io import make_iovec, make_ioring, register_fd, deregister_fd


def print_usage():
    """Print usage instructions"""
    print("Usage: python usrbio_read.py <mount_point> <file_path>")
    print("Example: python usrbio_read.py /hf3fs-cluster /path/to/file.txt")


def read_file_usrbio(mount_point, file_path):
    """
    Read a file using USRBIO API

    Args:
        mount_point: 3FS mount point path
        file_path: Path to the file to read
    """
    print("USRBIO File Reading Example (Python)")
    print("=" * 40)
    print(f"Mount point: {mount_point}")
    print(f"File path: {file_path}\n")

    # Configuration
    BUFFER_SIZE = 1024 * 1024  # 1MB buffer
    CHUNK_SIZE = 512 * 1024    # 512KB per read operation
    NUM_ENTRIES = 10           # Max concurrent I/O operations

    try:
        # Step 1: Get file size
        print("Step 1: Getting file information...")
        stat_info = os.stat(file_path)
        file_size = stat_info.st_size
        print(f"File size: {file_size} bytes ({file_size / 1024:.2f} KB)")

        # Step 2: Create shared memory buffer
        print("\nStep 2: Creating shared memory buffer...")
        shm = SharedMemory(size=BUFFER_SIZE, create=True)
        print(f"Shared memory created: {BUFFER_SIZE / 1024:.2f} KB")

        # Step 3: Create iovec (I/O vector)
        print("\nStep 3: Creating iovec...")
        iov = make_iovec(
            shm,              # shared memory
            mount_point,      # mount point
            0,                # block_size (0 = single buffer)
            -1                # numa (-1 = current NUMA node)
        )
        shm.unlink()  # Can unlink after make_iovec
        print("Iovec created successfully")

        # Step 4: Create ioring (I/O ring)
        print("\nStep 4: Creating ioring...")
        ior = make_ioring(
            mount_point,      # mount point
            NUM_ENTRIES,      # max entries
            True,             # for_read = True
            0                 # io_depth (0 = no batching)
        )
        print(f"Ioring created with {NUM_ENTRIES} entries")

        # Step 5: Open file
        print("\nStep 5: Opening file...")
        fd = os.open(file_path, os.O_RDONLY)
        print(f"File opened (fd: {fd})")

        # Step 6: Register file descriptor
        print("\nStep 6: Registering file descriptor...")
        register_fd(fd)
        print("File descriptor registered")

        # Step 7: Prepare read operations
        print("\nStep 7: Preparing read operations...")
        total_bytes_to_read = min(file_size, BUFFER_SIZE)
        offset = 0
        ios = []  # Keep references to prevent GC

        while offset < total_bytes_to_read:
            read_size = min(CHUNK_SIZE, total_bytes_to_read - offset)
            buffer_offset = offset % BUFFER_SIZE

            # Prepare I/O operation
            io_info = (
                iov[buffer_offset:buffer_offset + read_size],  # buffer slice
                fd,                                             # file descriptor
                offset                                          # file offset
            )
            ios.append(io_info)

            # Submit to ioring
            ior.prepare(
                io_info[0],     # iov slice
                True,           # for_read = True
                io_info[1],     # fd
                io_info[2],     # offset
                userdata=io_info  # userdata (must be referenced)
            )

            offset += read_size

        num_operations = len(ios)
        print(f"Prepared {num_operations} read operations")

        # Step 8: Submit and wait for completion
        print("\nStep 8: Submitting I/O operations and waiting...")
        results = ior.submit().wait(min_results=num_operations)
        print(f"Completed {len(results)} I/O operations")

        # Step 9: Process results
        print("\nStep 9: Processing results...")
        total_bytes_read = 0
        for i, res in enumerate(results):
            if res.result < 0:
                print(f"  Request {i}: FAILED (error code: {res.result})")
            else:
                total_bytes_read += res.result
                print(f"  Request {i}: read {res.result} bytes from offset {res.userdata[2]}")

        print("\n" + "=" * 40)
        print(f"Total bytes read: {total_bytes_read}")
        print(f"Read completion: {(total_bytes_read * 100.0) / total_bytes_to_read:.2f}%")

        # Step 10: Print file content (if small enough)
        if total_bytes_read <= 4096:  # Only print if <= 4KB
            print("\nFile content:")
            print("-" * 40)
            try:
                content = bytes(memoryview(iov)[:total_bytes_read])
                print(content.decode('utf-8', errors='replace'))
            except Exception as e:
                print(f"(Could not decode as text: {e})")
            print("-" * 40)

    except FileNotFoundError:
        print(f"Error: File not found: {file_path}")
        return 1
    except PermissionError:
        print(f"Error: Permission denied: {file_path}")
        return 1
    except Exception as e:
        print(f"Error: {e}")
        import traceback
        traceback.print_exc()
        return 1

    finally:
        # Step 11: Cleanup
        print("\nStep 11: Cleaning up...")
        try:
            deregister_fd(fd)
            os.close(fd)
            print("File closed and deregistered")
        except Exception as e:
            print(f"Warning: Cleanup failed: {e}")

    print("\nUSRBIO file reading completed successfully!")
    return 0


def main():
    """Main entry point"""
    if len(sys.argv) != 3:
        print_usage()
        return 1

    mount_point = sys.argv[1]
    file_path = sys.argv[2]

    return read_file_usrbio(mount_point, file_path)


if __name__ == "__main__":
    sys.exit(main())
