#pragma once
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>
#define FILE_READ 0
struct FakeGIFFile { std::string name; bool decodable; int frameResult; int delayMs; };
inline std::vector<FakeGIFFile> fakeFiles;
inline std::vector<std::string> attemptedFiles;
class File {
 public:
  int index = -1;
  int next = 0;
  bool root = false;
  uint32_t cursor = 0;
  File() = default;
  explicit File(int i) : index(i) {}
  explicit operator bool() const { return root || index >= 0; }
  uint32_t size() const { return 100; }
  void close() { index = -1; root = false; }
  int32_t read(uint8_t*, int32_t count) { cursor += count; return count; }
  uint32_t position() const { return cursor; }
  bool seek(int32_t pos) { cursor = pos; return true; }
  File openNextFile() { return next < static_cast<int>(fakeFiles.size()) ? File(next++) : File(); }
  bool isDirectory() const { return false; }
  const char* name() const { return fakeFiles[index].name.c_str(); }
};
struct FakeSD {
  File open(const char* path, int = 0) {
    if (std::strcmp(path, "/") == 0) { File f; f.root = true; return f; }
    for (size_t i = 0; i < fakeFiles.size(); ++i) {
      if (fakeFiles[i].name == path) return File(static_cast<int>(i));
    }
    return File();
  }
};
inline FakeSD SD;
