# Лабораторная 1 — Сканер локальной сети

## Структура

- `scanner.c` — единственный исходный файл

## Как работает

Программа выполняет три этапа:

### 1. Перечисление сетевых интерфейсов

Функция `get_interfaces()` использует `getifaddrs()` для получения списка всех сетевых интерфейсов. Из списка отфильтровываются loopback и неактивные интерфейсы. Для каждого интерфейса сохраняются IP-адрес, маска подсети и MAC-адрес.

MAC-адрес извлекается из записей канального уровня: на macOS — из `AF_LINK` (структура `sockaddr_dl`), на Linux — из `AF_PACKET` (структура `sockaddr_ll`).

### 2. ICMP ping-sweep

Функция `ping_sweep()` вычисляет диапазон адресов подсети по формуле:

```
network  = IP & mask
broadcast = network | ~mask
hosts     = от network+1 до broadcast-1
```

На каждый адрес отправляется ICMP Echo Request. На macOS используется `SOCK_DGRAM/IPPROTO_ICMP` (не требует root), на Linux — `SOCK_RAW/IPPROTO_ICMP` (требует root). Контрольная сумма ICMP вычисляется стандартным алгоритмом Internet Checksum.

Цель ping-sweep — заставить ОС послать ARP-запросы, чтобы заполнить ARP-таблицу.

### 3. Чтение ARP-таблицы

Функция `read_arp_table()` читает ARP-кэш ОС:

- **macOS**: системный вызов `sysctl()` с параметрами `CTL_NET/PF_ROUTE/NET_RT_FLAGS/RTF_LLINFO`. Ответ — цепочка структур `rt_msghdr`, за каждой следуют `sockaddr_in` (IP) и `sockaddr_dl` (MAC).
- **Linux**: парсинг файла `/proc/net/arp`.

Для каждого найденного узла вызывается `getnameinfo()` с флагом `NI_NAMEREQD` для обратного DNS-разрешения имени хоста.

## Сборка и запуск

```
make
./scanner          # macOS
sudo ./scanner     # Linux
make test          # тесты
```
