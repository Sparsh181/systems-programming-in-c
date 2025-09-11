#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"
#include "kernel/fcntl.h"


int
main(int argc, char *argv[])
{
  int fd;
  char buf[100];
  int bytes_read;
  uint64 initial_count, final_count;

  // Get initial read count
  initial_count = getreadcount();
  printf("Initial read count: %d\n", (int)initial_count);

  // Create a test file with some content
  fd = open("testfile.txt", O_CREATE | O_WRONLY);
  if (fd < 0) {
    printf("Error: cannot create testfile.txt\n");
    exit(1);
  }
  
  // Write some test data (more than 100 bytes to ensure we can read 100)
  char test_data[] = "This is a test file with more than 100 bytes of content. "
                     "This line is added to make sure we have enough data to read 100 bytes from the file. "
                     "Additional content to ensure sufficient data for testing purposes.";
  write(fd, test_data, sizeof(test_data) - 1);
  close(fd);

  // Now open the file for reading
  fd = open("testfile.txt", O_RDONLY);
  if (fd < 0) {
    printf("Error: cannot open testfile.txt for reading\n");
    exit(1);
  }

  // Read exactly 100 bytes from the file
  bytes_read = read(fd, buf, 100);
  if (bytes_read < 0) {
    printf("Error: read failed\n");
    close(fd);
    exit(1);
  }

  printf("Successfully read %d bytes from file\n", bytes_read);
  close(fd);

  // Get final read count
  final_count = getreadcount();
  printf("Final read count: %d\n", (int)final_count);

  // Verify the increase
  uint64 expected_increase = bytes_read;
  uint64 actual_increase = 0;
  
  if (final_count < initial_count) {
      actual_increase = (final_count + (uint64)0xFFFFFFFFFFFFFFFF) - initial_count + 1;
  } else {
      actual_increase = final_count - initial_count;
  }
  
  printf("Expected increase: %ld\n", expected_increase);
  printf("Actual increase: %ld\n", actual_increase);

  if (actual_increase == expected_increase) {
    printf("SUCCESS: Read count increased correctly!\n");
  } else {
    printf("ERROR: Read count did not increase as expected\n");
  }

  unlink("testfile.txt");
  exit(0);
}