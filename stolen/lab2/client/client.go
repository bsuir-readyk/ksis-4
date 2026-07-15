package main

import (
	"bufio"
	"encoding/gob"
	"fmt"
	"net"
	"os"
	"path/filepath"
	"strings"
)

type DataPacket struct {
	IsFile   bool
	Text     string
	FileName string
	FileData []byte
}

func main() {
	var ip, port string
	fmt.Print("Введите IP-адрес сервера: ")
	fmt.Scanln(&ip)
	fmt.Print("Введите порт сервера: ")
	fmt.Scanln(&port)

	address := ip + ":" + port

	conn, err := net.Dial("tcp", address)
	if err != nil {
		fmt.Println("Не удалось подключиться к серверу:", err)
		os.Exit(1)
	}
	defer conn.Close()

	fmt.Println("Подключение успешно! Вводите текст для отправки.")
	fmt.Println("Для отправки файла используйте: /file <путь_к_файлу> (например: /file image.png)")

	encoder := gob.NewEncoder(conn)

	go func() {
		decoder := gob.NewDecoder(conn)
		for {
			var packet DataPacket
			err := decoder.Decode(&packet)
			if err != nil {
				fmt.Println("\nОтключено от сервера.")
				os.Exit(0)
			}

			if packet.IsFile {
				savePath := "received_" + packet.FileName
				err := os.WriteFile(savePath, packet.FileData, 0644)
				if err != nil {
					fmt.Printf("\nОшибка сохранения файла %s: %v\n> ", packet.FileName, err)
				} else {
					fmt.Printf("\nПолучен файл! Сохранен как: %s\n> ", savePath)
				}
			} else {
				fmt.Printf("\nСообщение: %s\n> ", packet.Text)
			}
		}
	}()

	scanner := bufio.NewScanner(os.Stdin)
	for {
		fmt.Print("> ")
		if !scanner.Scan() {
			break
		}
		input := strings.TrimSpace(scanner.Text())
		if input == "" {
			continue
		}

		packet := DataPacket{}

		if strings.HasPrefix(input, "/file ") {
			filePath := strings.TrimSpace(strings.TrimPrefix(input, "/file "))
			data, err := os.ReadFile(filePath)
			if err != nil {
				fmt.Println("Ошибка чтения файла:", err)
				continue
			}
			packet.IsFile = true
			packet.FileName = filepath.Base(filePath)
			packet.FileData = data
			fmt.Println("Отправка файла...")
		} else {
			packet.IsFile = false
			packet.Text = input
		}

		err = encoder.Encode(&packet)
		if err != nil {
			fmt.Println("Ошибка отправки:", err)
			break
		}
	}
}
