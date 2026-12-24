/**
 * @file fake_i2c.cc
 * @brief Stand-in for the two PCA9685 boards, loaded with LD_PRELOAD.
 *
 * SPDX-License-Identifier: MIT
 *
 * It lets the real servo node run, unchanged, on a machine with no robot. Every
 * ioctl on the file named by FAKE_I2C_BUS is answered here; a finished pulse
 * width is written to FAKE_I2C_LOG as
 *
 *     <monotonic nanoseconds> <board address> <channel> <counter ticks>
 *
 * and each transfer takes as long as it would on a 100 kHz bus. It refuses to
 * load over anything in /dev, so it cannot be pointed at a real bus.
 */

#include <dlfcn.h>
#include <linux/i2c-dev.h>
#include <linux/i2c.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#include <array>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>

namespace {

constexpr int kLed0OnLow{0x06};
constexpr int kAllLedOnLow{0xFA};
constexpr long kByteWriteNs{290000};  // 29 bits: start, 3 x 9, stop

std::map<int, int> g_address;                              // descriptor -> board
std::map<int, std::array<std::uint8_t, 256>> g_registers;  // board -> registers

bool IsFakeBus(const int fd) {
  static const char* const bus = std::getenv("FAKE_I2C_BUS");
  if (bus == nullptr || std::string{bus}.rfind("/dev/", 0) == 0) {
    std::fputs("fake_i2c: FAKE_I2C_BUS must name an ordinary file\n", stderr);
    std::_Exit(2);
  }
  struct stat wanted{};
  struct stat opened{};
  return stat(bus, &wanted) == 0 && fstat(fd, &opened) == 0 && wanted.st_ino == opened.st_ino &&
         wanted.st_dev == opened.st_dev;
}

void Record(const int board, const int channel, const int ticks) {
  static std::FILE* const log = std::fopen(std::getenv("FAKE_I2C_LOG"), "a");
  timespec now{};
  clock_gettime(CLOCK_MONOTONIC, &now);
  std::fprintf(log, "%lld %d %d %d\n", now.tv_sec * 1000000000LL + now.tv_nsec, board, channel, ticks);
  std::fflush(log);
}

int Transfer(const int board, i2c_smbus_ioctl_data* request) {
  auto& registers = g_registers[board];
  const timespec pause{0, kByteWriteNs};
  nanosleep(&pause, nullptr);

  const int reg = request->command;
  if (request->read_write == I2C_SMBUS_READ) {
    request->data->byte = registers[reg];
    return 0;
  }
  registers[reg] = request->data->byte;
  // The high byte of OFF is the last of the four registers of a channel.
  if (reg >= kLed0OnLow && reg < kLed0OnLow + 64 && (reg - kLed0OnLow) % 4 == 3) {
    Record(board, (reg - kLed0OnLow) / 4, registers[reg - 1] | (registers[reg] << 8));
  } else if (reg == kAllLedOnLow + 3) {
    Record(board, -1, registers[reg - 1] | (registers[reg] << 8));
  }
  return 0;
}

}  // namespace

extern "C" int ioctl(int fd, unsigned long request, ...) noexcept {
  va_list arguments;
  va_start(arguments, request);
  void* argument = va_arg(arguments, void*);
  va_end(arguments);

  if ((request == I2C_SLAVE || request == I2C_SMBUS) && IsFakeBus(fd)) {
    if (request == I2C_SLAVE) {
      g_address[fd] = static_cast<int>(reinterpret_cast<std::uintptr_t>(argument));
      return 0;
    }
    return Transfer(g_address[fd], static_cast<i2c_smbus_ioctl_data*>(argument));
  }

  using Ioctl = int (*)(int, unsigned long, ...);
  static const auto real = reinterpret_cast<Ioctl>(dlsym(RTLD_NEXT, "ioctl"));
  return real(fd, request, argument);
}
