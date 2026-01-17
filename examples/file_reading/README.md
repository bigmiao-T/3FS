# File Reading Examples

This directory contains examples demonstrating different approaches to reading files from the 3FS (Fire-Flyer File System).

## Overview

3FS provides multiple APIs for file operations:

1. **Basic Client API** - Standard file system operations (open, read, close, etc.)
2. **USRBIO API** - High-performance zero-copy I/O using shared memory and I/O rings

## Examples

### 1. Basic File Reading (C++)

**File:** `basic_read.cc`

A simple example using the `hf3fs::lib::IClient` API for standard file reading operations.

**Features:**
- Client creation and connection
- File opening and closing
- Sequential file reading in chunks
- Error handling

**Build:**
```bash
# Assuming you have the 3FS development environment set up
g++ -std=c++17 basic_read.cc \
    -I../../src/lib/api \
    -L../../build/lib \
    -lhf3fs \
    -o basic_read
```

**Usage:**
```bash
./basic_read <mount_name> <token> <file_path>

# Example:
./basic_read /hf3fs-cluster my-token /path/to/file.txt
```

**When to use:**
- Simple file reading tasks
- Text file processing
- Standard sequential I/O patterns

---

### 2. USRBIO High-Performance Reading (C)

**File:** `usrbio_read.c`

A high-performance example using the USRBIO API with zero-copy shared memory.

**Features:**
- Shared memory buffer (Iov) creation
- I/O ring (Ior) for batching operations
- File descriptor registration
- Asynchronous batch I/O operations
- Zero-copy data transfer

**Build:**
```bash
gcc usrbio_read.c \
    -I../../src/lib/api \
    -L../../build/lib \
    -lhf3fs_usrbio \
    -o usrbio_read
```

**Usage:**
```bash
./usrbio_read <mount_point> <file_path>

# Example:
./usrbio_read /hf3fs-cluster /path/to/large_file.bin
```

**When to use:**
- Large file I/O operations
- High-throughput applications
- Batch processing
- Performance-critical workloads
- Network file system optimization

**Performance benefits:**
- Bypasses FUSE size limitations
- Zero-copy data transfer
- Batch I/O operations
- Reduced context switches

---

### 3. USRBIO Python Reading

**File:** `usrbio_read.py`

A Python implementation of USRBIO file reading using the `hf3fs_fuse` module.

**Features:**
- Pythonic API for USRBIO
- Shared memory management
- I/O ring operations
- Asynchronous I/O workflow

**Requirements:**
```bash
# Ensure hf3fs_fuse Python module is installed
# This is typically built with the 3FS project
```

**Usage:**
```bash
python3 usrbio_read.py <mount_point> <file_path>

# Example:
python3 usrbio_read.py /hf3fs-cluster /path/to/file.txt
```

**When to use:**
- Python-based applications
- Rapid prototyping
- Data science workflows
- Integration with Python data processing libraries

---

## API Comparison

| Feature | Basic API | USRBIO API |
|---------|-----------|------------|
| **Language** | C++ | C/Python |
| **Performance** | Good | Excellent |
| **Complexity** | Simple | Moderate |
| **Zero-copy** | No | Yes |
| **Batch I/O** | No | Yes |
| **Best for** | General use | High-performance |
| **Memory** | Kernel buffers | Shared memory |

## Key Concepts

### USRBIO API

**Iov (I/O Vector):**
- Shared memory region for zero-copy operations
- Shared between user process and FUSE process
- Includes InfiniBand (IB) memory registration
- All read data goes into Iov

**Ior (I/O Ring):**
- Small shared memory ring for communication
- Similar to Linux io_uring
- Supports batching I/O operations
- Multiple rings recommended for multi-threading

**File Descriptor Registration:**
- Required for USRBIO operations
- Maps user-space FDs to FUSE process
- Enables efficient I/O preparation

## Workflow Comparison

### Basic API Workflow
1. Create client
2. Open file
3. Read data (blocking)
4. Close file

### USRBIO API Workflow
1. Create I/O ring (Ior)
2. Create shared memory (Iov)
3. Open file
4. Register file descriptor
5. Prepare I/O requests
6. Submit requests (batch)
7. Wait for completion
8. Process results
9. Cleanup

## Performance Tips

### For USRBIO:
- Use larger buffer sizes for better throughput
- Batch multiple I/O operations
- Align reads to block boundaries when possible
- Use multiple I/O rings for multi-threaded applications
- Consider NUMA placement for shared memory

### General:
- Read in larger chunks for sequential access
- Use appropriate buffer sizes (4KB - 4MB typical)
- Reuse buffers when possible
- Handle errors gracefully

## Building All Examples

```bash
# From the project root directory
cd examples/file_reading

# Build C++ basic example
g++ -std=c++17 basic_read.cc \
    -I../../src/lib/api \
    -L../../build/lib \
    -lhf3fs \
    -o basic_read

# Build C USRBIO example
gcc usrbio_read.c \
    -I../../src/lib/api \
    -L../../build/lib \
    -lhf3fs_usrbio \
    -o usrbio_read

# Python example requires no build (interpreted)
```

## Prerequisites

1. **3FS must be mounted:**
   ```bash
   # Verify mount
   mount | grep hf3fs
   ```

2. **Required libraries:**
   - `libhf3fs.so` (for basic_read)
   - `libhf3fs_usrbio.so` (for usrbio_read)
   - `hf3fs_fuse` Python module (for Python example)

3. **Access credentials:**
   - Valid mount name
   - Authentication token (for basic API)

## Troubleshooting

**Error: Failed to create client**
- Verify mount point is correct
- Check authentication token
- Ensure 3FS is properly mounted

**Error: Failed to open file**
- Check file path is correct
- Verify file permissions
- Ensure file exists in 3FS

**Error: Failed to register fd**
- Ensure USRBIO is enabled in FUSE process
- Check shared memory permissions
- Verify mount point is correct

**Performance issues:**
- Increase buffer size
- Use USRBIO for large files
- Check network connectivity
- Verify NUMA configuration

## Further Reading

- [USRBIO API Documentation](../../src/lib/api/UsrbIo.md)
- [3FS Client API Header](../../src/lib/api/hf3fs.h)
- [USRBIO Header](../../src/lib/api/hf3fs_usrbio.h)
- [Python FUSE Demo](../../hf3fs_fuse/fuse_demo.py)

## Contributing

When adding new examples:
1. Follow existing code style
2. Include comprehensive comments
3. Add error handling
4. Update this README
5. Test on actual 3FS mount

## License

These examples are part of the 3FS project and follow the same license.
