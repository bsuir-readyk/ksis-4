import { execSync } from "node:child_process";
import dns from "node:dns";
import os from "node:os";

// ── Helpers ──────────────────────────────────────────────────────────────────

const fmt_mac = (m) => m || "??:??:??:??:??:??";

/** Calculate network range from IP + netmask (CIDR) */
function subnet_range(ip, mask) {
  const ip_n = ip2int(ip);
  const mask_n = ip2int(mask);
  const net = ip_n & mask_n;
  const bcast = net | ~mask_n >>> 0;
  const prefix = mask_n.toString(2).split("1").length - 1;
  return { net, bcast, prefix, net_str: int2ip(net) };
}

const ip2int = (ip) =>
  ip.split(".").reduce((a, o) => (a << 8) | +o, 0) >>> 0;
const int2ip = (n) =>
  [n >>> 24, (n >> 16) & 255, (n >> 8) & 255, n & 255].join(".");

// ── 1. Local interfaces ─────────────────────────────────────────────────────

function get_interfaces() {
  const ifaces = os.networkInterfaces();
  const result = [];
  for (const [name, addrs] of Object.entries(ifaces)) {
    for (const a of addrs) {
      if (a.family === "IPv4" && !a.internal) {
        result.push({ name, ip: a.address, mask: a.netmask, mac: a.mac });
      }
    }
  }
  return result;
}

// ── 2. Ping sweep ───────────────────────────────────────────────────────────

function ping_sweep(iface) {
  const { net, bcast } = subnet_range(iface.ip, iface.mask);
  const count = bcast - net - 1;
  if (count <= 0 || count > 4096) {
    console.log(`  Subnet too large (${count} hosts), skipping ping sweep`);
    return;
  }

  console.log(`  Sending ${count} pings...`);

  // Fire-and-forget pings in parallel via shell
  const addrs = [];
  for (let a = net + 1; a < bcast; a++) addrs.push(int2ip(a));

  // Batch ping — macOS: -c1 -W100(ms), Linux: -c1 -W1(sec)
  const is_mac = process.platform === "darwin";
  const flag = is_mac ? "-W 100" : "-W 1";

  // Run pings in background subshells, wait for all
  const cmd = addrs
    .map((ip) => `ping -c1 ${flag} ${ip} >/dev/null 2>&1 &`)
    .join("\n");

  try {
    execSync(`sh -c '${cmd}\nwait'`, { timeout: 15000 });
  } catch {
    /* timeouts are fine */
  }

  console.log("  Waiting for ARP table to populate...");
  execSync("sleep 1");
}

// ── 3. Read ARP table ───────────────────────────────────────────────────────

function read_arp_table() {
  const hosts = [];

  // Try `arp -a` (macOS + most Linux), fallback to `ip neigh` (modern Linux)
  let out;
  try {
    out = execSync("arp -a 2>/dev/null", { encoding: "utf-8" });
    // Format: hostname (ip) at mac on iface [...]
    for (const line of out.split("\n")) {
      const m = line.match(
        /^(\S+)\s+\((\d+\.\d+\.\d+\.\d+)\)\s+at\s+([0-9a-f:]+)/i,
      );
      if (!m) continue;
      const [, name, ip, mac] = m;
      if (mac === "(incomplete)") continue;
      const norm_mac = mac
        .split(":")
        .map((h) => h.padStart(2, "0"))
        .join(":");
      hosts.push({ ip, mac: norm_mac, hostname: name === "?" ? "-" : name });
    }
  } catch {
    console.error("[err] arp not available.");
  }

  return hosts;
}

// ── 4. Reverse DNS for unresolved hosts ─────────────────────────────────────

async function resolve_hostnames(hosts) {
  await Promise.allSettled(
    hosts.map(async (h) => {
      if (h.hostname !== "-") return;
      try {
        const [name] = await dns.promises.reverse(h.ip);
        h.hostname = name;
      } catch {
        /* stay "-" */
      }
    }),
  );
}

// ── Main ────────────────────────────────────────────────────────────────────

async function main() {
  console.log("=== Local Network Scanner ===\n");

  const ifaces = get_interfaces();
  if (!ifaces.length) {
    console.error("No active network interfaces found.");
    process.exit(1);
  }

  // Show local interfaces
  console.log(`--- Local Host: ${os.hostname()} ---\n`);
  for (const iface of ifaces) {
    const { prefix, net_str } = subnet_range(iface.ip, iface.mask);
    console.log(`  ${iface.name}`);
    console.log(`    IP:   ${iface.ip}`);
    console.log(`    Net:  ${net_str}/${prefix}`);
    console.log(`    MAC:  ${fmt_mac(iface.mac)}`);
    console.log();
  }

  // Ping sweep each subnet
  for (const iface of ifaces) {
    console.log(`--- Scanning ${iface.name} (${iface.ip}) ---`);
    ping_sweep(iface);
    console.log();
  }

  // Read ARP + resolve
  const hosts = read_arp_table();
  await resolve_hostnames(hosts);

  // Display
  console.log(`--- Discovered Hosts (${hosts.length}) ---\n`);
  console.log(
    `  ${"IP".padEnd(16)}  ${"MAC".padEnd(18)}  Hostname`,
  );
  console.log(
    `  ${"----".padEnd(16)}  ${"---".padEnd(18)}  --------`,
  );
  for (const h of hosts) {
    console.log(
      `  ${h.ip.padEnd(16)}  ${h.mac.padEnd(18)}  ${h.hostname}`,
    );
  }

  console.log("\nDone.");
}

main();
