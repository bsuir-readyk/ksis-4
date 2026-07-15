# КСИС — Лабораторные работы

## Лабораторная 1 — Сканер локальной сети

Сканирует локальную сеть, отображает MAC-адреса и имена узлов. Поддерживает несколько сетевых интерфейсов.

```
cd lab1 && make
./scanner
```

## Лабораторная 2 — Обмен сообщениями и файлами (Socket API)

TCP чат-сервер с поддержкой нескольких клиентов и передачи файлов. IP и порт задаются при запуске.

```
cd lab2 && make
./server 5000
./client 127.0.0.1 5000
```

Команды клиента: текст — отправка сообщения, `/file <путь>` — отправка файла, `/quit` — выход.

## Лабораторная 3 — Файловое хранилище (HTTP REST)

HTTP-сервер на TypeScript, Node.js и h3 с методами GET, PUT, POST, DELETE, COPY, MOVE. Файлы хранятся в `./storage/`, клиент доступен в браузере.

```
cd lab3
pnpm install
pnpm start

pnpm client 127.0.0.1 8080 PUT    /file.txt local.txt
pnpm client 127.0.0.1 8080 GET    /file.txt
pnpm client 127.0.0.1 8080 POST   /file.txt append.txt
pnpm client 127.0.0.1 8080 DELETE /file.txt
pnpm client 127.0.0.1 8080 COPY   /file.txt /copy.txt
pnpm client 127.0.0.1 8080 MOVE   /copy.txt /moved.txt
```
