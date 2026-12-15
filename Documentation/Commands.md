HarixOS Shell Commands
=======================

Core shell commands
- `help` — Show help and command list
- `info` — Show system, flash and memory information
- `reboot` — Restart the device
- `clear` — Clear serial console (emulator)
- `update check` — Check for system updates via GitHub
- `pull <url> <path>` — Download file from the internet (HTTP/HTTPS)
- `time` — Show time and NTP sync options
- `schedule` — Manage background tasks (CRON-like)

Filesystem (`fs`) commands
- `pwd` — Print current working directory
- `ls [path]` — List directory contents
- `cd <path>` — Change directory (supports `..` and absolute paths)
- `mkdir <path>` — Create directory recursively
- `touch <path>` — Create empty file
- `cat <file>` — Display file contents
- `write <file> <text...>` — Overwrite file with text
- `append <file> <text...>` — Append text to file
- `rm <path>` — Remove file or empty directory
- `cp <src> <dst>` — Copy files (not recursive)
- `mv <src> <dst>` — Move/rename files
- `format` — Format LittleFS filesystem (erases data)

Apps
- `notepad <path>` — Open interactive line editor
- `settings` — Show and edit persistent shell settings (e.g., `settings update on|off`)
- `calc <expr>` — Evaluate arithmetic expressions

HTTP file server
- `serve <file> [port]` — Start a simple HTTP server serving the provided file as the index. If not connected to Wi‑Fi the shell will prompt for SSID and password. Returns the device IP and port when started.
- `serve stop` — Stop the HTTP server.
- `serve status` — Show current server status and served file.

Notes: When serving a file (for example `/www/index.html`), linked resources referenced by paths in the HTML (e.g., `/script.js`, `/styles.css`) will also be served from the same directory. The server logs each request to Serial.

Networking
- `wifi scan` — Scan available networks
- `wifi connect '<ssid>' '<pass>'` — Connect to Wi‑Fi (use quotes for SSID/Pass)
- `wifi status` — Show Wi‑Fi status

Hardware
- `gpio read <pin>` — Read GPIO
- `gpio write <pin> <on|off|toggle|0|1>` — Set GPIO output
- `i2c scan` — Scan for I2C devices

Examples
- Create and edit a file:

```
mkdir notes
cd notes
notepad todo.txt
```

- Quick filesystem check:

```
ls /
pwd
cat /harixos/settings.cfg
```


OLED display (SSD1306)
---------------------

HarixOS supports 96x32 SSD1306-compatible I2C OLED displays.

```text
oled begin [address] [sda_gpio] [scl_gpio]
oled status
oled clear
oled text <x> <y> <text>
oled pixel <x> <y>
oled line <x0> <y0> <x1> <y1>
oled invert <on|off>
```

D1 mini default wiring: SDA D3/GPIO0, SCL D2/GPIO4, address 0x3C. The display is initialized by `oled begin`; it is not automatically enabled at boot.

microSD storage (SPI)
---------------------

Use a FAT16/FAT32 card. On a D1 mini the default wiring is SCK D5/GPIO14, MISO D6/GPIO12, MOSI D7/GPIO13, CS D0/GPIO16. Power the module according to its voltage requirements.

Mount the card into the normal filesystem namespace:

```text
mount sd /sd
ls /
cd /sd
mkdir /sd/docs
write /sd/docs/hello.txt "Hello from HarixOS"
cat /sd/docs/hello.txt
cp /sd/docs/hello.txt /hello.txt
umount /sd
```

All regular filesystem commands (ls, cd, mkdir, touch, rm, cp, mv, cat, write, and append) work under the mount point. The default mount point is /sd; sd info reports mount status. Leave the mounted directory before unmounting. LittleFS remains the root filesystem and paths outside /sd continue to use LittleFS.
