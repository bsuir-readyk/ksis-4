package main

import (
	"encoding/gob"
	"fmt"
	"net"
	"os"
	"sync"
)

type DataPacket struct {
	IsFile   bool
	Text     string
	FileName string
	FileData []byte
}

var (
	clients   = make(map[net.Conn]*gob.Encoder)
	clientsMu sync.Mutex
)

func main() {
	var ip, port string
	fmt.Print("Введите IP-адрес для сервера (например, 127.0.0.1 или 0.0.0.0): ")
	fmt.Scanln(&ip)
	fmt.Print("Введите порт (например, 8080): ")
	fmt.Scanln(&port)

	address := ip + ":" + port

	listener, err := net.Listen("tcp", address)
	if err != nil {
		fmt.Println("Ошибка при создании сокета!")
		fmt.Println("Возможно, порт уже используется другой программой, или указан неверный IP.")
		fmt.Println("Детали ошибки:", err)
		os.Exit(1)
	}
	defer listener.Close()

	fmt.Println("Сервер успешно запущен и слушает", address)

	for {
		conn, err := listener.Accept()
		if err != nil {
			fmt.Println("Ошибка подключения клиента:", err)
			continue
		}
		fmt.Println("Новый клиент подключен:", conn.RemoteAddr())

		clientsMu.Lock()
		clients[conn] = gob.NewEncoder(conn)
		clientsMu.Unlock()

		go handleClient(conn)
	}
}

func handleClient(conn net.Conn) {
	defer func() {
		clientsMu.Lock()
		delete(clients, conn)
		clientsMu.Unlock()
		conn.Close()
		fmt.Println("Клиент отключился:", conn.RemoteAddr())
	}()

	decoder := gob.NewDecoder(conn)
	for {
		var packet DataPacket

		err := decoder.Decode(&packet)
		if err != nil {
			return
		}
		clientsMu.Lock()
		for c, enc := range clients {
			if c != conn {
				err := enc.Encode(&packet)
				if err != nil {
					fmt.Println("Ошибка отправки клиенту:", err)
				}
			}
		}
		clientsMu.Unlock()
	}
}
