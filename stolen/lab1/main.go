package main

import (
	"encoding/binary"
	"fmt"
	"net"
	"os/exec"
	"runtime"
	"strings"
	"sync"
)

type Result struct {
	IP   string
	MAC  string
	Name string
}

func main() {
	tryFlushArp()
	interfaces, err := net.Interfaces()
	if err != nil {
		panic(err)
	}

	for _, iface := range interfaces {
		if iface.Flags&net.FlagUp == 0 || iface.Flags&net.FlagLoopback != 0 {
			continue
		}

		addrs, err := iface.Addrs()
		if err != nil {
			continue
		}

		for _, addr := range addrs {
			ipNet, ok := addr.(*net.IPNet)

			if !ok || ipNet.IP.To4() == nil {
				continue
			}

			fmt.Println("------------------------------------------------")
			fmt.Printf("Интерфейс: %s\n", iface.Name)
			fmt.Printf("Мой IP: %s\n", ipNet.IP)
			fmt.Printf("Маска: %s\n", net.IP(ipNet.Mask))
			fmt.Printf("Мой MAC: %s\n", iface.HardwareAddr)
			fmt.Println("Сканирование...")

			scanSubnet(ipNet)
		}
	}
}

func scanSubnet(ipNet *net.IPNet) {
	ipVal := binary.BigEndian.Uint32(ipNet.IP.To4())
	maskVal := binary.BigEndian.Uint32(ipNet.Mask)
	networkStart := ipVal & maskVal
	broadcastEnd := networkStart | (^maskVal)

	results := make(chan Result, 100)
	var wg sync.WaitGroup
	sem := make(chan struct{}, 200)

	for i := networkStart + 1; i < broadcastEnd; i++ {
		ipBytes := make(net.IP, 4)
		binary.BigEndian.PutUint32(ipBytes, i)
		targetIP := ipBytes.String()

		if targetIP == ipNet.IP.String() {
			continue
		}

		wg.Add(1)
		go func(ip string) {
			defer wg.Done()
			sem <- struct{}{}
			defer func() { <-sem }()

			isHostUp(ip)

			mac := getMacFromArp(ip)

			if mac != "Не определен" && mac != "Не найден (ARP)" && len(mac) > 0 {
				names, _ := net.LookupAddr(ip)
				name := ""
				if len(names) > 0 {
					name = names[0]
				}

				results <- Result{IP: ip, MAC: mac, Name: name}
			}
		}(targetIP)
	}

	go func() {
		wg.Wait()
		close(results)
	}()

	for res := range results {
		fmt.Printf("[НАЙДЕН] IP: %-15s MAC: %-17s Имя: %s\n", res.IP, res.MAC, res.Name)
	}
}

func isHostUp(ip string) bool {
	var cmd *exec.Cmd
	switch runtime.GOOS {
	case "windows":
		cmd = exec.Command("ping", "-n", "1", "-w", "100", ip)
	case "darwin":
		cmd = exec.Command("ping", "-c", "1", "-W", "1000", ip)
	default:
		cmd = exec.Command("ping", "-c", "1", "-W", "1", ip)
	}
	return cmd.Run() == nil
}

func getMacFromArp(ip string) string {
	var cmd *exec.Cmd
	switch runtime.GOOS {
	case "darwin":
		cmd = exec.Command("arp", "-n", ip)
	default:
		cmd = exec.Command("arp", "-a", ip)
	}

	output, err := cmd.Output()
	if err != nil {
		return "Не определен"
	}
	outStr := string(output)
	fields := strings.Fields(outStr)
	for _, field := range fields {
		if len(field) == 17 && (strings.Contains(field, ":") || strings.Contains(field, "-")) {
			return field
		}
	}
	return "Не найден (ARP)"
}

func tryFlushArp() {
	var cmd *exec.Cmd
	switch runtime.GOOS {
	case "windows":
		cmd = exec.Command("arp", "-d", "*")
	case "darwin", "freebsd", "openbsd", "netbsd":
		cmd = exec.Command("arp", "-d", "-a")
	default:
		cmd = exec.Command("ip", "neigh", "flush", "all")
	}

	err := cmd.Run()
	if err != nil {
		fmt.Printf("[Info] Не удалось очистить ARP-кэш: %v. Используем текущий.\n", err)
	} else {
		fmt.Println("[Info] ARP-кэш успешно очищен.")
	}
}
