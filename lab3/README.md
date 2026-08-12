# Лабораторная работа 3: файловый HTTP API

Все методы работают с путём `/api/v1/files/<file>`.

```sh
pnpm client 127.0.0.1 8080 PUT    /file.txt local.txt
pnpm client 127.0.0.1 8080 GET    /file.txt
pnpm client 127.0.0.1 8080 POST   /file.txt append.txt
pnpm client 127.0.0.1 8080 DELETE /file.txt
pnpm client 127.0.0.1 8080 COPY   /file.txt /copy.txt
pnpm client 127.0.0.1 8080 MOVE   /copy.txt /moved.txt
```

Для `COPY` и `MOVE` путь назначения передается в заголовке `Destination`.
