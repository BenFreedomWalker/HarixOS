#include "filesystem.h"
#include <SD.h>
#include <SPI.h>

namespace harixos {
namespace {
String sdMountPoint;
bool sdMounted = false;

String trimPath(String path) {
  path.replace("\\", "/");
  while (path.indexOf("//") >= 0) path.replace("//", "/");
  while (path.length() > 1 && path.endsWith("/")) path.remove(path.length() - 1);
  if (!path.startsWith("/")) path = "/" + path;
  return path;
}

bool pathOnSd(const String &path) {
  String p = trimPath(path);
  return sdMounted && (p == sdMountPoint || p.startsWith(sdMountPoint + "/"));
}

FS *filesystemForPath(const String &path, String &relative) {
  String p = trimPath(path);
  if (pathOnSd(p)) {
    relative = p.substring(sdMountPoint.length());
    if (relative.length() == 0) relative = "/";
    return &SDFS;
  }
  relative = p;
  return &LittleFS;
}

String joinPath(const String &base, const String &child) {
  if (child.startsWith("/")) return trimPath(child);
  String p = trimPath(base);
  if (p != "/") p += "/";
  return trimPath(p + child);
}

bool ensureDirectory(FS &fs, const String &path) {
  if (path.length() == 0 || path == "/") return true;
  if (fs.exists(path)) {
    File existing = fs.open(path, "r");
    bool directory = existing && existing.isDirectory();
    if (existing) existing.close();
    return directory;
  }
  int slash = path.lastIndexOf('/');
  if (slash > 0) {
    String parent = path.substring(0, slash);
    if (!ensureDirectory(fs, parent)) return false;
  }
  return fs.mkdir(path);
}

bool removeRecursive(FS &fs, const String &path) {
  File item = fs.open(path, "r");
  if (!item) return false;
  if (!item.isDirectory()) {
    item.close();
    return fs.remove(path);
  }
  item.close();
  Dir dir = fs.openDir(path);
  while (dir.next()) {
    String name = dir.fileName();
    String child = name.startsWith("/") ? name : joinPath(path, name);
    if (!removeRecursive(fs, child)) return false;
    yield();
  }
  return fs.rmdir(path);
}
} // namespace

String normalizePath(const String &path) { return trimPath(path); }

String resolvePath(const String &cwd, const String &input) {
  if (input.length() == 0 || input == ".") return trimPath(cwd);
  if (input.startsWith("/")) return trimPath(input);
  return joinPath(cwd, input);
}

String parentPath(const String &path) {
  String p = trimPath(path);
  if (p == "/") return "/";
  int slash = p.lastIndexOf('/');
  return slash <= 0 ? "/" : p.substring(0, slash);
}

String fileName(const String &path) {
  String p = trimPath(path);
  int slash = p.lastIndexOf('/');
  return slash < 0 ? p : p.substring(slash + 1);
}

bool mountSdFilesystem(const String &mountPoint, uint8_t chipSelect) {
  if (sdMounted) return false;
  String point = trimPath(mountPoint);
  if (point == "/" || point == "/." || point.lastIndexOf('/') != 0) return false;
  SPI.begin();
  if (!SD.begin(chipSelect)) return false;
  sdMountPoint = point;
  sdMounted = true;
  return true;
}

bool unmountSdFilesystem(const String &mountPoint) {
  if (!sdMounted) return false;
  if (trimPath(mountPoint) != sdMountPoint) return false;
  SD.end();
  sdMounted = false;
  sdMountPoint = "";
  return true;
}

bool isSdMounted() { return sdMounted; }
String sdMountPath() { return sdMounted ? sdMountPoint : String(); }

bool exists(const String &path) {
  String rel;
  FS *fs = filesystemForPath(path, rel);
  if (pathOnSd(path) && rel == "/") return true;
  if (sdMounted && trimPath(path) == sdMountPoint) return true;
  return fs->exists(rel);
}

bool isDirectory(const String &path) {
  String rel;
  FS *fs = filesystemForPath(path, rel);
  if (sdMounted && trimPath(path) == sdMountPoint) return true;
  File f = fs->open(rel, "r");
  if (!f) return false;
  bool result = f.isDirectory();
  f.close();
  return result;
}

bool makeDirectory(const String &path) {
  String rel;
  FS *fs = filesystemForPath(path, rel);
  if (sdMounted && trimPath(path) == sdMountPoint) return true;
  if (fs->exists(rel)) return isDirectory(path);
  return ensureDirectory(*fs, rel);
}

bool touch(const String &path) {
  String rel;
  FS *fs = filesystemForPath(path, rel);
  if (sdMounted && trimPath(path) == sdMountPoint) return false;
  if (fs->exists(rel)) return true;
  if (!ensureDirectory(*fs, parentPath(rel))) return false;
  File f = fs->open(rel, "w");
  if (!f) return false;
  f.close();
  return true;
}

bool writeText(const String &path, const String &content, bool append) {
  String rel;
  FS *fs = filesystemForPath(path, rel);
  if (sdMounted && trimPath(path) == sdMountPoint) return false;
  if (!ensureDirectory(*fs, parentPath(rel))) return false;
  File f = fs->open(rel, append ? "a" : "w");
  if (!f) return false;
  size_t written = f.print(content);
  f.close();
  return written == content.length();
}

String readText(const String &path) {
  String rel;
  FS *fs = filesystemForPath(path, rel);
  File f = fs->open(rel, "r");
  if (!f || f.isDirectory()) { if (f) f.close(); return String(); }
  String result = f.readString();
  f.close();
  return result;
}

bool copyFile(const String &sourcePath, const String &destinationPath) {
  String src, dst;
  FS *sourceFs = filesystemForPath(sourcePath, src);
  FS *destinationFs = filesystemForPath(destinationPath, dst);
  File input = sourceFs->open(src, "r");
  if (!input || input.isDirectory()) { if (input) input.close(); return false; }
  if (!ensureDirectory(*destinationFs, parentPath(dst))) { input.close(); return false; }
  File output = destinationFs->open(dst, "w");
  if (!output) { input.close(); return false; }
  while (input.available()) {
    output.write(static_cast<uint8_t>(input.read()));
    yield();
  }
  input.close();
  output.close();
  return true;
}

bool movePath(const String &sourcePath, const String &destinationPath) {
  if (!copyFile(sourcePath, destinationPath)) return false;
  return removePath(sourcePath);
}

bool removePath(const String &path) {
  String p = trimPath(path);
  if (p == "/" || (sdMounted && p == sdMountPoint)) return false;
  String rel;
  FS *fs = filesystemForPath(p, rel);
  if (!fs->exists(rel)) return false;
  return removeRecursive(*fs, rel);
}

void listDirectory(const String &path, Print &out, bool recursive, uint8_t depth) {
  String rel;
  FS *fs = filesystemForPath(path, rel);
  String p = trimPath(path);

  if (sdMounted && p == sdMountPoint) rel = "/";
  if (!fs->exists(rel) && !(sdMounted && p == sdMountPoint)) {
    out.printf("Path not found: %s\r\n", p.c_str());
    return;
  }
  File check = fs->open(rel, "r");
  if (!check || !check.isDirectory()) {
    if (check) check.close();
    out.printf("%s\r\n", p.c_str());
    return;
  }
  check.close();

  Dir dir = fs->openDir(rel);
  while (dir.next()) {
    String name = dir.fileName();
    if (sdMounted && p == "/" && name == sdMountPoint.substring(1)) continue;
    String childRel = name.startsWith("/") ? name : joinPath(rel, name);
    File item = fs->open(childRel, "r");
    bool isDir = item && item.isDirectory();
    size_t size = item ? item.size() : 0;
    if (item) item.close();
    for (uint8_t i = 0; i < depth; ++i) out.print("  ");
    out.printf("%s%s  %u bytes\r\n", name.c_str(), isDir ? "/" : "", static_cast<unsigned>(size));
    if (recursive && isDir) {
      String childPath = joinPath(p, name);
      listDirectory(childPath, out, true, static_cast<uint8_t>(depth + 1));
    }
    yield();
  }

  // The mount itself is a virtual directory in its parent.
  if (sdMounted && p == "/" && depth == 0) {
    out.printf("%s/  <mounted SD>\r\n", sdMountPoint.substring(1).c_str());
  }
}
} // namespace harixos
