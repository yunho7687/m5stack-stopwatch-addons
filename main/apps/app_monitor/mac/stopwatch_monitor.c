/*
 * SPDX-FileCopyrightText: 2026 Yunho Ding
 *
 * SPDX-License-Identifier: MIT
 */
// Sends the load, temperature, memory and power of this Mac to the StopWatch while its app Monitor is open. Runs in
// the background as a normal user, needs no permission, and only reads. For Macs with Apple silicon.
//
//   stopwatch-monitor start    run in the background until the owner logs out; replaces one that is running
//   stopwatch-monitor stop
//   stopwatch-monitor status   exit code 0 when it is running
//   stopwatch-monitor print    write the lines to the terminal instead
//   stopwatch-monitor send <port>
//
// Without a watch it only waits for one, and uses no processor time. The format of a line is in ../model/mac_stats.h.
#include <CoreFoundation/CoreFoundation.h>
#include <IOKit/IOKitLib.h>
#include <IOKit/serial/IOSerialKeys.h>
#include <errno.h>
#include <fcntl.h>
#include <mach/mach.h>
#include <mach-o/dyld.h>
#include <signal.h>
#include <spawn.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>
#include <sys/ioctl.h>
#include <sys/sysctl.h>
#include <sys/wait.h>
#include <termios.h>
#include <unistd.h>

extern char** environ;

// Must match ../usb/monitor_link.cpp. The port for flashing has another product ID and name, and is never opened.
enum { VendorId = 0x303A, ProductId = 0x4003 };
#define PRODUCT_NAME CFSTR("StopWatch Monitor")

static const double IntervalSeconds = 1.0;

/* ----------------------------------- SMC ----------------------------------- */
// The sensors of the Mac. Apple does not document them; everything read here may be missing on another Mac.
typedef struct {
    uint32_t key;
    struct {
        uint8_t major, minor, build, reserved;
        uint16_t release;
    } version;
    struct {
        uint16_t version, length;
        uint32_t cpu, gpu, memory;
    } limits;
    struct {
        uint32_t size, type;
        uint8_t attributes;
    } info;
    uint8_t result, status, command;
    uint32_t index;
    uint8_t bytes[32];
} SmcMessage;
_Static_assert(sizeof(SmcMessage) == 80, "The driver expects this layout");

enum { SmcSelector = 2, SmcRead = 5, SmcKeyAt = 8, SmcInfo = 9 };
enum { MaxSensors = 160 };

typedef struct {
    uint32_t keys[MaxSensors];
    int count;
} Sensors;

static io_connect_t smc;
static Sensors cpu_sensors, gpu_sensors;

static uint32_t code(const char* text)
{
    return (uint32_t)text[0] << 24 | (uint32_t)text[1] << 16 | (uint32_t)text[2] << 8 | (uint32_t)text[3];
}

static bool smc_call(const SmcMessage* in, SmcMessage* out)
{
    size_t size = sizeof(*out);
    return smc && IOConnectCallStructMethod(smc, SmcSelector, in, sizeof(*in), out, &size) == KERN_SUCCESS &&
           out->result == 0;
}

static bool smc_float(uint32_t key, float* value)
{
    const SmcMessage in = {.key = key, .info.size = sizeof(*value), .command = SmcRead};
    SmcMessage out      = {0};
    if (!smc_call(&in, &out)) return false;
    memcpy(value, out.bytes, sizeof(*value));
    return true;
}

static void add_sensor(uint32_t key)
{
    // Tp and Te: the cores of the processor. Tg: the graphics cores. What follows differs between the chips.
    const char kind  = (char)(key >> 16);
    Sensors* sensors = kind == 'p' || kind == 'e' ? &cpu_sensors : kind == 'g' ? &gpu_sensors : NULL;
    if (key >> 24 != 'T' || !sensors || sensors->count == MaxSensors) return;

    const SmcMessage in = {.key = key, .command = SmcInfo};
    SmcMessage out      = {0};
    if (smc_call(&in, &out) && out.info.type == code("flt ")) sensors->keys[sensors->count++] = key;
}

static void open_smc(void)
{
    const io_service_t service = IOServiceGetMatchingService(kIOMainPortDefault, IOServiceMatching("AppleSMC"));
    if (!service) return;
    if (IOServiceOpen(service, mach_task_self(), 0, &smc) != KERN_SUCCESS) smc = 0;
    IOObjectRelease(service);

    const SmcMessage in = {.key = code("#KEY"), .info.size = 4, .command = SmcRead};
    SmcMessage out      = {0};
    if (!smc_call(&in, &out)) return;
    const uint32_t count = (uint32_t)out.bytes[0] << 24 | out.bytes[1] << 16 | out.bytes[2] << 8 | out.bytes[3];
    for (uint32_t i = 0; i < count; ++i) {
        const SmcMessage at = {.command = SmcKeyAt, .index = i};
        SmcMessage key      = {0};
        if (smc_call(&at, &key)) add_sensor(key.key);
    }
}

// The average: single sensors are up to 20 degrees above it, and jump.
static bool temperature(const Sensors* sensors, float* average)
{
    float sum = 0;
    int count = 0;
    for (int i = 0; i < sensors->count; ++i) {
        float value;
        // Cores that are off report nonsense.
        if (!smc_float(sensors->keys[i], &value) || !(value > 10 && value < 130)) continue;
        sum += value;
        ++count;
    }
    if (count) *average = sum / (float)count;
    return count > 0;
}

/* ---------------------------------- System --------------------------------- */
static mach_port_t host;
static io_service_t gpu;

// Since the last call.
static bool cpu_load(float* percent)
{
    static uint32_t last_busy, last_idle;
    host_cpu_load_info_data_t load;
    mach_msg_type_number_t count = HOST_CPU_LOAD_INFO_COUNT;
    if (host_statistics(host, HOST_CPU_LOAD_INFO, (host_info_t)&load, &count) != KERN_SUCCESS) return false;
    const uint32_t now_busy =
        load.cpu_ticks[CPU_STATE_USER] + load.cpu_ticks[CPU_STATE_SYSTEM] + load.cpu_ticks[CPU_STATE_NICE];
    const uint32_t busy = now_busy - last_busy, idle = load.cpu_ticks[CPU_STATE_IDLE] - last_idle;
    last_busy = now_busy;
    last_idle = load.cpu_ticks[CPU_STATE_IDLE];
    if (busy + idle == 0) return false;
    *percent = 100.0f * (float)busy / (float)(busy + idle);
    return true;
}

static bool gpu_load(float* percent)
{
    CFDictionaryRef statistics =
        gpu ? IORegistryEntryCreateCFProperty(gpu, CFSTR("PerformanceStatistics"), kCFAllocatorDefault, 0) : NULL;
    if (!statistics) return false;
    CFNumberRef value = CFDictionaryGetValue(statistics, CFSTR("Device Utilization %"));
    const bool found  = value && CFNumberGetValue(value, kCFNumberFloat32Type, percent);
    CFRelease(statistics);
    return found;
}

// As "Memory Used" in Activity Monitor, in GB.
static bool memory(float* used, float* total)
{
    vm_statistics64_data_t vm;
    mach_msg_type_number_t count = HOST_VM_INFO64_COUNT;
    uint64_t size                = 0;
    size_t length                = sizeof(size);
    if (host_statistics64(host, HOST_VM_INFO64, (host_info64_t)&vm, &count) != KERN_SUCCESS ||
        sysctlbyname("hw.memsize", &size, &length, NULL, 0) != 0)
        return false;
    const double pages =
        (double)vm.internal_page_count - vm.purgeable_count + vm.wire_count + vm.compressor_page_count;
    *used  = (float)(pages * vm_page_size / (1 << 30));
    *total = (float)((double)size / (1 << 30));
    return true;
}

static void open_sources(void)
{
    host = mach_host_self();
    gpu  = IOServiceGetMatchingService(kIOMainPortDefault, IOServiceMatching("IOAccelerator"));
    open_smc();
    float ignored;
    cpu_load(&ignored);
}

// What cannot be read is left out. Returns the length.
static int make_line(char* line, size_t size)
{
    int length = snprintf(line, size, "M1");
    float a, b;
#define ADD(...) length += snprintf(line + length, size - (size_t)length, __VA_ARGS__)
    if (cpu_load(&a)) ADD(" cpu=%.0f", a);
    if (gpu_load(&a)) ADD(" gpu=%.0f", a);
    if (temperature(&cpu_sensors, &a)) ADD(" ct=%.0f", a);
    if (temperature(&gpu_sensors, &a)) ADD(" gt=%.0f", a);
    if (memory(&a, &b)) ADD(" mem=%.1f max=%.0f", a, b);
    if (smc_float(code("PSTR"), &a) && a > 0) ADD(" w=%.1f", a);
    ADD("\n");
#undef ADD
    return length;
}

/* ----------------------------------- Port ---------------------------------- */
static int port = -1;
static CFRunLoopTimerRef timer;

static bool open_port(const char* path)
{
    port = open(path, O_RDWR | O_NOCTTY | O_NONBLOCK | O_CLOEXEC);
    if (port < 0) return false;
    struct termios settings;
    if (ioctl(port, TIOCEXCL) == 0 && tcgetattr(port, &settings) == 0) {
        cfmakeraw(&settings);
        settings.c_cflag |= CLOCAL;
        if (tcsetattr(port, TCSANOW, &settings) == 0) return true;
    }
    close(port);
    port = -1;
    return false;
}

static void close_port(void)
{
    if (port < 0) return;
    tcflush(port, TCIOFLUSH);  // Closing would wait for a watch that no longer reads.
    close(port);
    port = -1;
}

static bool has_number(io_service_t service, CFStringRef key, int wanted)
{
    CFTypeRef property = IORegistryEntrySearchCFProperty(service, kIOServicePlane, key, kCFAllocatorDefault,
                                                         kIORegistryIterateRecursively | kIORegistryIterateParents);
    int value          = -1;
    if (property && CFGetTypeID(property) == CFNumberGetTypeID())
        CFNumberGetValue(property, kCFNumberIntType, &value);
    if (property) CFRelease(property);
    return value == wanted;
}

static bool is_watch(io_service_t service)
{
    if (!has_number(service, CFSTR("idVendor"), VendorId) || !has_number(service, CFSTR("idProduct"), ProductId))
        return false;
    CFTypeRef name = IORegistryEntrySearchCFProperty(service, kIOServicePlane, CFSTR("USB Product Name"),
                                                     kCFAllocatorDefault,
                                                     kIORegistryIterateRecursively | kIORegistryIterateParents);
    const bool same = name && CFEqual(name, PRODUCT_NAME);
    if (name) CFRelease(name);
    return same;
}

// Opens the port of the watch if there is one. *present: there is one, even if it cannot be opened yet.
static bool connect_watch(bool* present)
{
    *present = false;
    io_iterator_t ports;
    if (IOServiceGetMatchingServices(kIOMainPortDefault, IOServiceMatching(kIOSerialBSDServiceValue), &ports) !=
        KERN_SUCCESS)
        return false;
    io_service_t service;
    while ((service = IOIteratorNext(ports))) {
        if (port < 0 && is_watch(service)) {
            char path[256];
            CFStringRef device =
                IORegistryEntryCreateCFProperty(service, CFSTR(kIOCalloutDeviceKey), kCFAllocatorDefault, 0);
            *present = true;
            if (device && CFStringGetCString(device, path, sizeof(path), kCFStringEncodingUTF8)) open_port(path);
            if (device) CFRelease(device);
        }
        IOObjectRelease(service);
    }
    IOObjectRelease(ports);
    return port >= 0;
}

static void set_timer(bool on)
{
    CFRunLoopTimerSetNextFireDate(timer, CFAbsoluteTimeGetCurrent() + (on ? IntervalSeconds : 1e10));
}

static void send_line(void)
{
    char line[160];
    const int length = make_line(line, sizeof(line));
    // A watch that does not read misses a line. Any other error means that it is gone.
    if (write(port, line, (size_t)length) < 0 && errno != EAGAIN && errno != EINTR) close_port();
}

static void on_timer(CFRunLoopTimerRef unused_timer, void* unused)
{
    (void)unused_timer, (void)unused;
    if (port >= 0) {
        send_line();
        if (port >= 0) return;
    }
    bool present;
    if (!connect_watch(&present) && !present) set_timer(false);  // on_port starts it again.
}

static void on_port(void* unused, io_iterator_t ports)
{
    (void)unused;
    io_service_t service;
    while ((service = IOIteratorNext(ports))) IOObjectRelease(service);  // Otherwise no more notifications come.
    set_timer(true);
}

/* -------------------------------- Background ------------------------------- */
// The lock lives as long as the process, so a process ID in a locked file is always the right one.
static int open_lock(void)
{
    char path[1024];
    const size_t length = confstr(_CS_DARWIN_USER_TEMP_DIR, path, sizeof(path));
    if (length == 0 || length + 32 > sizeof(path)) return -1;
    strlcat(path, "stopwatch-monitor.lock", sizeof(path));
    return open(path, O_RDWR | O_CREAT | O_NOFOLLOW | O_CLOEXEC, 0600);
}

// 0: not running.
static pid_t running_process(int lock)
{
    if (flock(lock, LOCK_EX | LOCK_NB) == 0) {
        flock(lock, LOCK_UN);
        return 0;
    }
    char text[16]        = "";
    const ssize_t length = pread(lock, text, sizeof(text) - 1, 0);
    return length > 0 ? (pid_t)atoi(text) : 0;
}

static bool stop(int lock)
{
    for (int i = 0; i < 50; ++i) {
        const pid_t process = running_process(lock);
        if (process <= 1) return flock(lock, LOCK_EX | LOCK_NB) == 0 && flock(lock, LOCK_UN) == 0;
        if (i == 0) kill(process, SIGTERM);
        usleep(40 * 1000);
    }
    return false;
}

static int run(int lock)
{
    if (flock(lock, LOCK_EX | LOCK_NB) != 0) return 1;
    char text[16];
    const int length = snprintf(text, sizeof(text), "%d\n", getpid());
    if (ftruncate(lock, 0) != 0 || pwrite(lock, text, (size_t)length, 0) != length) return 1;

    open_sources();
    timer = CFRunLoopTimerCreate(kCFAllocatorDefault, 0, IntervalSeconds, 0, 0, on_timer, NULL);
    CFRunLoopTimerSetTolerance(timer, IntervalSeconds / 10);
    CFRunLoopAddTimer(CFRunLoopGetCurrent(), timer, kCFRunLoopDefaultMode);

    IONotificationPortRef notifications = IONotificationPortCreate(kIOMainPortDefault);
    CFRunLoopAddSource(CFRunLoopGetCurrent(), IONotificationPortGetRunLoopSource(notifications),
                       kCFRunLoopDefaultMode);
    io_iterator_t ports;
    if (IOServiceAddMatchingNotification(notifications, kIOFirstMatchNotification,
                                         IOServiceMatching(kIOSerialBSDServiceValue), on_port, NULL,
                                         &ports) != KERN_SUCCESS)
        return 1;
    on_port(NULL, ports);
    CFRunLoopRun();
    return 0;
}

static int start(int lock)
{
    if (!stop(lock)) {
        fprintf(stderr, "The one that is running does not stop.\n");
        return 1;
    }
    char path[1024];
    uint32_t size = sizeof(path);
    if (_NSGetExecutablePath(path, &size) != 0) return 1;

    // In a session of its own, so that closing the Terminal window does not end it.
    posix_spawnattr_t attributes;
    posix_spawn_file_actions_t files;
    posix_spawnattr_init(&attributes);
    posix_spawnattr_setflags(&attributes, POSIX_SPAWN_SETSID | POSIX_SPAWN_CLOEXEC_DEFAULT);
    posix_spawn_file_actions_init(&files);
    posix_spawn_file_actions_addopen(&files, 0, "/dev/null", O_RDONLY, 0);
    posix_spawn_file_actions_addopen(&files, 1, "/dev/null", O_WRONLY, 0);
    posix_spawn_file_actions_addopen(&files, 2, "/dev/null", O_WRONLY, 0);
    posix_spawn_file_actions_addchdir_np(&files, "/");  // The drive of the watch must stay free to leave.
    char* arguments[] = {"stopwatch-monitor", "run", NULL};
    pid_t process;
    if (posix_spawn(&process, path, &files, &attributes, arguments, environ) != 0) return 1;

    for (int i = 0; i < 50; ++i) {
        if (waitpid(process, NULL, WNOHANG) != 0) return 1;
        if (running_process(lock) == process) return 0;
        usleep(40 * 1000);
    }
    return 1;
}

static int stream(int output)
{
    open_sources();
    char line[160];
    for (;;) {
        usleep((useconds_t)(IntervalSeconds * 1e6));
        const int length = make_line(line, sizeof(line));
        if (write(output, line, (size_t)length) < 0) return 1;
    }
}

int main(int count, char** arguments)
{
    const char* command = count > 1 ? arguments[1] : "";
    if (!strcmp(command, "print")) return stream(STDOUT_FILENO);
    if (!strcmp(command, "send") && count > 2) return open_port(arguments[2]) ? stream(port) : 1;

    const int lock = open_lock();
    if (lock < 0) return 1;
    if (!strcmp(command, "run")) return run(lock);
    if (!strcmp(command, "start")) return start(lock);
    if (!strcmp(command, "stop")) return stop(lock) ? 0 : 1;
    if (!strcmp(command, "status")) return running_process(lock) ? 0 : 1;
    fprintf(stderr, "usage: stopwatch-monitor start | stop | status | print | send <port>\n");
    return 2;
}
