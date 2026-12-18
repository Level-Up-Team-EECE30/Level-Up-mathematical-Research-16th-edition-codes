#include <WiFi.h>
#include <cstring>
#include <math.h>
#include "esp_netif.h"
#include "esp_netif_net_stack.h"
#include "esp_wifi.h"
#include "sdkconfig.h"
#include "lwip/err.h"
#include "lwip/pbuf.h"
#include "lwip/netif.h"

#if !defined(CONFIG_LWIP_IP_FORWARD) || !CONFIG_LWIP_IP_FORWARD
#error "Use an ESP32 package with CONFIG_LWIP_IP_FORWARD enabled."
#endif
#if !defined(CONFIG_LWIP_IPV4_NAPT) || !CONFIG_LWIP_IPV4_NAPT
#error "Use an ESP32 package with CONFIG_LWIP_IPV4_NAPT enabled."
#endif

const char* HOME_SSID = "Basel";
const char* HOME_PASS = "basel_2005";
const char* AP_SSID = "salah";
const char* AP_PASS = "Elsa7lab12345";

const uint32_t REPORT_INTERVAL_MS = 2000;
const uint32_t RSSI_SAMPLE_MS     = 250;
const uint32_t HOOK_CHECK_MS      = 1000;

const float RSSI_AT_1M    = -40.0f;
const float PATH_LOSS_EXP = 3.0f;

const uint32_t CONNECT_TIMEOUT_MS = 30000;
const uint32_t CHECK_INTERVAL_MS = 5000;
const IPAddress AP_MASK(255, 255, 255, 0);
const IPAddress AP_CANDIDATES[] = {
  IPAddress(192,168,4,1), IPAddress(192,168,50,1),
  IPAddress(172,31,250,1), IPAddress(10,250,250,1)
};
IPAddress apIP = AP_CANDIDATES[0];
IPAddress savedIP, savedMask, savedGateway, savedDNS;
bool enabled = false, apStarted = false, natEnabled = false;
bool configured = false, wasConnected = false;

bool apRefreshPending = true;
uint32_t lastAttempt = 0, lastCheck = 0, lastSignal = 0;

volatile uint32_t apRxBytes = 0;
volatile uint32_t apTxBytes = 0;

netif_input_fn      origApInput  = nullptr;
netif_linkoutput_fn origApOutput = nullptr;

uint32_t lastRxBytes = 0, lastTxBytes = 0;
uint64_t totalRxBytes = 0, totalTxBytes = 0;
double peakRxMbps = 0.0, peakTxMbps = 0.0;

int32_t  rssiSum = 0;
uint16_t rssiCount = 0;
uint32_t lastRssiSample = 0, lastHookCheck = 0;

err_t apInputHook(struct pbuf* p, struct netif* inp) {
  apRxBytes = apRxBytes + p->tot_len;
  if (!origApInput) { pbuf_free(p); return ERR_IF; }
  return origApInput(p, inp);
}

err_t apOutputHook(struct netif* nif, struct pbuf* p) {
  if (!origApOutput) return ERR_IF;
  uint32_t len = p->tot_len;
  err_t err = origApOutput(nif, p);
  if (err == ERR_OK) apTxBytes = apTxBytes + len;
  return err;
}

void installTrafficHooks() {
  esp_netif_t* ap = esp_netif_get_handle_from_ifkey("WIFI_AP_DEF");
  if (!ap) return;
  struct netif* nif = (struct netif*)esp_netif_get_netif_impl(ap);
  if (!nif) return;
  if (nif->input != apInputHook) {
    origApInput = nif->input;
    nif->input = apInputHook;
  }
  if (nif->linkoutput != apOutputHook) {
    origApOutput = nif->linkoutput;
    nif->linkoutput = apOutputHook;
  }
}

float estimateDistanceM(float rssi) {
  return powf(10.0f, (RSSI_AT_1M - rssi) / (10.0f * PATH_LOSS_EXP));
}

void formatDistance(float rssi, char* out, size_t n) {
  float d = estimateDistanceM(rssi);
  if (d > 99.0f) snprintf(out, n, ">99 m");
  else           snprintf(out, n, "~%.1f m", d);
}

bool checkError(esp_err_t err, const char* operation) {
  if (err == ESP_OK) return true;
  Serial.printf("ERROR: %s: %s\n", operation, esp_err_to_name(err));
  return false;
}

bool validSettings() {
  if (!strlen(HOME_SSID) || strlen(HOME_SSID) > 32 ||
      !strlen(AP_SSID) || strlen(AP_SSID) > 32) {
    Serial.println("ERROR: Wi-Fi names must contain 1-32 bytes.");
    return false;
  }
  if (strlen(AP_PASS) < 8 || strlen(AP_PASS) > 63) {
    Serial.println("ERROR: AP_PASS must contain 8-63 characters.");
    return false;
  }
  return true;
}

const char* signalQuality(int rssi) {
  if (rssi >= -50) return "Excellent";
  if (rssi >= -60) return "Good";
  if (rssi >= -70) return "Fair";
  if (rssi >= -80) return "Weak";
  return "Very weak";
}

int signalPercent(int rssi) {
  if (rssi <= -100) return 0;
  if (rssi >= -50) return 100;
  return 2 * (rssi + 100);
}

void printSignal(bool connected, uint32_t elapsedMs) {
  Serial.println("================ Status ================");

  if (connected) {
    float avg = rssiCount ? (float)rssiSum / rssiCount : (float)WiFi.RSSI();
    int rssi = (int)lroundf(avg);
    char dist[16];
    formatDistance(avg, dist, sizeof(dist));
    Serial.printf("Home Wi-Fi (%s): %d dBm | %d%% | %s | channel %d\n",
                  HOME_SSID, rssi, signalPercent(rssi), signalQuality(rssi),
                  WiFi.channel());
    Serial.printf("Distance from router: %s (rough estimate from RSSI)\n", dist);
  } else {
    Serial.printf("Home Wi-Fi (%s): not connected\n", HOME_SSID);
    Serial.println("Distance from router: unknown");
  }
  rssiSum = 0;
  rssiCount = 0;

  uint32_t rx = apRxBytes, tx = apTxBytes;
  uint32_t dRx = rx - lastRxBytes;
  uint32_t dTx = tx - lastTxBytes;
  lastRxBytes = rx;
  lastTxBytes = tx;
  totalRxBytes += dRx;
  totalTxBytes += dTx;

  double secs = elapsedMs > 0 ? elapsedMs / 1000.0 : 1.0;
  double rxMbps = (dRx * 8.0) / (secs * 1e6);
  double txMbps = (dTx * 8.0) / (secs * 1e6);
  if (rxMbps > peakRxMbps) peakRxMbps = rxMbps;
  if (txMbps > peakTxMbps) peakTxMbps = txMbps;

  Serial.printf("AP speed (average over last %.1f s):\n", secs);
  Serial.printf("  Arriving (RX, devices -> ESP32): %7.2f Mbps | peak %.2f | total %.2f MB\n",
                rxMbps, peakRxMbps, totalRxBytes / 1048576.0);
  Serial.printf("  Leaving  (TX, ESP32 -> devices): %7.2f Mbps | peak %.2f | total %.2f MB\n",
                txMbps, peakTxMbps, totalTxBytes / 1048576.0);

  wifi_sta_list_t list;
  memset(&list, 0, sizeof(list));
  if (esp_wifi_ap_get_sta_list(&list) != ESP_OK) {
    Serial.println("Connected devices: could not read list.");
    return;
  }
  if (list.num == 0) {
    Serial.println("Connected devices: none");
    return;
  }
  Serial.printf("Connected devices: %d\n", list.num);
  for (int i = 0; i < list.num; i++) {
    const uint8_t* m = list.sta[i].mac;
    int rssi = list.sta[i].rssi;
    char dist[16];
    formatDistance((float)rssi, dist, sizeof(dist));
    Serial.printf("  %02X:%02X:%02X:%02X:%02X:%02X: %d dBm | %d%% | %s | %s from ESP32\n",
                  m[0], m[1], m[2], m[3], m[4], m[5],
                  rssi, signalPercent(rssi), signalQuality(rssi), dist);
  }
}

uint32_t ipNumber(IPAddress ip) {
  return (uint32_t(ip[0]) << 24) | (uint32_t(ip[1]) << 16) |
         (uint32_t(ip[2]) << 8) | uint32_t(ip[3]);
}
bool overlaps(IPAddress candidate) {
  uint32_t mask = ipNumber(AP_MASK) & ipNumber(WiFi.subnetMask());
  return (ipNumber(candidate) & mask) == (ipNumber(WiFi.localIP()) & mask);
}
bool chooseAPAddress() {
  if (!overlaps(apIP)) return true;
  for (const IPAddress& candidate : AP_CANDIDATES) {
    if (!overlaps(candidate)) {
      apIP = candidate;
      Serial.print("Subnet conflict: changing AP address to ");
      Serial.println(apIP);
      return true;
    }
  }
  Serial.println("ERROR: All AP candidates overlap home Wi-Fi.");
  Serial.println("Add a non-overlapping private /24 address to AP_CANDIDATES.");
  return false;
}
bool disableNAT() {
  if (!natEnabled) return true;
  esp_netif_t* ap = esp_netif_get_handle_from_ifkey("WIFI_AP_DEF");
  if (!ap) { Serial.println("ERROR: AP interface missing."); return false; }
  if (!checkError(esp_netif_napt_disable(ap), "Disable NAPT")) return false;
  natEnabled = false;
  return true;
}

int apChannel() {
  int ch = (WiFi.status() == WL_CONNECTED) ? WiFi.channel() : 1;
  return (ch >= 1 && ch <= 13) ? ch : 1;
}

bool startAP() {
  if (!WiFi.softAPConfig(apIP, apIP, AP_MASK)) {
    Serial.println("ERROR: AP IP configuration failed."); return false;
  }
  if (!WiFi.softAP(AP_SSID, AP_PASS, apChannel())) {
    Serial.println("ERROR: Could not start access point."); return false;
  }
  apStarted = true;
  installTrafficHooks();
  Serial.printf("Access point: %s (channel %d)\n", AP_SSID, apChannel());
  Serial.print("AP address: "); Serial.println(WiFi.softAPIP());
  return true;
}

bool enableNAT(esp_netif_t* ap) {
  for (int attempt = 1; attempt <= 3; attempt++) {
    esp_err_t err = esp_netif_napt_enable(ap);
    if (err == ESP_OK) return true;
    Serial.printf("NAPT enable attempt %d/3 failed: %s | AP netif up: %s | free heap: %u bytes\n",
                  attempt, esp_err_to_name(err),
                  esp_netif_is_netif_up(ap) ? "yes" : "no",
                  (unsigned)ESP.getFreeHeap());
    delay(500);
  }
  return false;
}

bool configureRouter() {
  configured = false;
  esp_netif_t* sta = esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");
  if (!sta) { Serial.println("ERROR: Station interface missing."); return false; }
  esp_netif_dns_info_t dns = {};
  if (!checkError(esp_netif_get_dns_info(sta, ESP_NETIF_DNS_MAIN, &dns),
                  "Read upstream DNS")) return false;
  if (dns.ip.type != ESP_IPADDR_TYPE_V4 || dns.ip.u_addr.ip4.addr == 0) {
    Serial.println("ERROR: No upstream IPv4 DNS server. Will retry."); return false;
  }
  if (!disableNAT() || !chooseAPAddress()) return false;

  bool addressChanged = apStarted && WiFi.softAPIP() != apIP;
  if (!apStarted || apRefreshPending || addressChanged) {
    if (apStarted) {
      Serial.println("Refreshing AP/DHCP; clients will briefly disconnect.");
      if (!WiFi.softAPdisconnect(false)) {
        Serial.println("ERROR: Could not stop access point."); return false;
      }
      apStarted = false;
    }
    if (!startAP()) return false;
    apRefreshPending = false;
  }

  esp_netif_t* ap = esp_netif_get_handle_from_ifkey("WIFI_AP_DEF");
  if (!ap) { Serial.println("ERROR: AP interface missing."); return false; }
  esp_err_t err = esp_netif_dhcps_stop(ap);
  if (err != ESP_OK && err != ESP_ERR_ESP_NETIF_DHCP_ALREADY_STOPPED) {
    checkError(err, "Stop DHCP server"); return false;
  }
  uint8_t offerDNS = 1;
  bool dnsOK = checkError(esp_netif_set_dns_info(ap, ESP_NETIF_DNS_MAIN, &dns),
                          "Set AP DNS");
  bool offerOK = checkError(esp_netif_dhcps_option(
      ap, ESP_NETIF_OP_SET, ESP_NETIF_DOMAIN_NAME_SERVER,
      &offerDNS, sizeof(offerDNS)), "Enable DHCP DNS offer");

  bool dhcpOK = checkError(esp_netif_dhcps_start(ap), "Start DHCP server");
  if (!dnsOK || !offerOK || !dhcpOK) return false;
  if (!checkError(esp_netif_set_default_netif(sta), "Set upstream route")) return false;
  if (!enableNAT(ap)) {
    Serial.println("ERROR: Enable NAPT failed. Internet sharing is NOT active.");
    return false;
  }
  natEnabled = true;
  if (WiFi.status() != WL_CONNECTED) { disableNAT(); return false; }
  savedIP = WiFi.localIP(); savedMask = WiFi.subnetMask();
  savedGateway = WiFi.gatewayIP(); savedDNS = WiFi.dnsIP(0);
  configured = true;
  Serial.println("Router configured: upstream connected, DHCP/DNS and NAPT enabled.");
  Serial.println("Internet/cloud availability still depends on the home network.");
  Serial.print("Upstream IP: "); Serial.println(savedIP);
  Serial.print("Upstream DNS: "); Serial.println(savedDNS);
  Serial.printf("Connect your Growatt/device to: %s\n", AP_SSID);
  return true;
}

void setup() {
  Serial.begin(115200);
  delay(1000);

  Serial.printf("Chip: %s | ESP-IDF: %s\n", ESP.getChipModel(), ESP.getSdkVersion());
  if (!validSettings()) return;
  if (!WiFi.mode(WIFI_AP_STA)) {
    Serial.println("ERROR: Could not enable AP + station mode."); return;
  }
  WiFi.setAutoReconnect(true);
  startAP();
  Serial.printf("Connecting to home Wi-Fi: %s\n", HOME_SSID);
  WiFi.begin(HOME_SSID, HOME_PASS);
  lastAttempt = millis();
  lastSignal = millis();
  enabled = true;
}

void loop() {
  if (!enabled) { delay(100); return; }
  uint32_t now = millis();
  bool connected = WiFi.status() == WL_CONNECTED;

  if (uint32_t(now - lastHookCheck) >= HOOK_CHECK_MS) {
    lastHookCheck = now;
    installTrafficHooks();
  }

  if (connected && uint32_t(now - lastRssiSample) >= RSSI_SAMPLE_MS) {
    lastRssiSample = now;
    int r = WiFi.RSSI();
    if (r < 0) { rssiSum += r; rssiCount++; }
  }

  if (!connected) {
    if (wasConnected) {
      Serial.println("Home Wi-Fi disconnected. AP has no upstream connection.");
      configured = false;
      disableNAT();
      lastAttempt = now;
    }
    wasConnected = false;
    if (uint32_t(now - lastAttempt) >= CONNECT_TIMEOUT_MS) {
      lastAttempt = now;
      Serial.println("Still offline: retrying. Check 2.4 GHz Wi-Fi and credentials.");
      WiFi.disconnect(false, false);
      WiFi.begin(HOME_SSID, HOME_PASS);
    }
    if (!apStarted && uint32_t(now - lastCheck) >= CHECK_INTERVAL_MS) {
      lastCheck = now;
      startAP();
    }
  } else {
    if (!wasConnected) {
      configured = false;
      apRefreshPending = true;
      lastCheck = now - CHECK_INTERVAL_MS;
    }
    wasConnected = true;
    if (uint32_t(now - lastCheck) >= CHECK_INTERVAL_MS) {
      lastCheck = now;
      bool changed = WiFi.localIP() != savedIP || WiFi.subnetMask() != savedMask ||
                     WiFi.gatewayIP() != savedGateway || WiFi.dnsIP(0) != savedDNS;
      if (configured && changed) {
        configured = false;
        apRefreshPending = true;
      }
      if (!configured) configureRouter();
    }
  }

  if (uint32_t(now - lastSignal) >= REPORT_INTERVAL_MS) {
    uint32_t elapsed = now - lastSignal;
    lastSignal = now;
    printSignal(connected, elapsed);
  }

  delay(50);
}
