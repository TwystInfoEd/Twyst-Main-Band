#include "../include/ble_band.h"

#include <NimBLEDevice.h>

namespace {

const char *kTargetName    = "Twyst-Secondary-Band";
const char *kServiceUuid   = "4fafc201-1fb5-459e-8fcc-c5c9c331914b";
const char *kSecRxUuid     = "beb5483e-36e1-4688-b7f5-ea07361b26a8";
const char *kSecTxUuid     = "beb5483f-36e1-4688-b7f5-ea07361b26a8";

enum class MainBleState {
    Idle,
    Scanning,
    Connecting,
    Ready,
    Lost,
};

static MainBleState s_state = MainBleState::Idle;
static NimBLEAdvertisedDevice *s_targetDevice = nullptr;
static NimBLEClient *s_client = nullptr;
static NimBLERemoteCharacteristic *s_secRx = nullptr;
static NimBLERemoteCharacteristic *s_secTx = nullptr;
static bool s_notificationsEnabled = false;
static bool s_disconnected = false;
static int s_disconnectReason = 0;
static unsigned long s_lostSinceMs = 0;
static unsigned long s_readySinceMs = 0;
static unsigned long s_lastTestCommandMs = 0;
static unsigned long s_lastLinkStatusMs = 0;

bool secondaryConnected() {
    return s_state == MainBleState::Ready;
}

const char *stateName() {
    switch (s_state) {
        case MainBleState::Idle:       return "idle";
        case MainBleState::Scanning:   return "scanning";
        case MainBleState::Connecting: return "connecting";
        case MainBleState::Ready:      return "ready";
        case MainBleState::Lost:       return "lost";
    }
    return "unknown";
}


void printLinkStatus() {
    Serial.printf("LINK secondary_connected=%d state=%s uptime_ms=%lu\n",
                  secondaryConnected() ? 1 : 0, stateName(), millis());
}

void clearTarget() {
    if (s_targetDevice != nullptr) {
        delete s_targetDevice;
        s_targetDevice = nullptr;
    }
}

void clearSessionFlags() {
    s_secRx = nullptr;
    s_secTx = nullptr;
    s_notificationsEnabled = false;
}

void setLostState(int reason) {
    s_disconnectReason = reason;
    s_disconnected = true;
    clearSessionFlags();
    clearTarget();
    s_lostSinceMs = millis();
    s_state = MainBleState::Lost;
}

void onSecondaryNotify(NimBLERemoteCharacteristic *characteristic, uint8_t *data, size_t length, bool isNotify) {
    (void)characteristic;
    (void)isNotify;

    String payload;
    payload.reserve(length + 1);
    for (size_t i = 0; i < length; ++i) {
        const char character = static_cast<char>(data[i]);
        if (character == '\r' || character == '\n' || (character >= 32 && character <= 126)) {
            payload += character;
        } else {
            payload += '?';
        }
    }
    payload.trim();

    Serial.printf("[MAIN-BLE] RX raw len=%u: ", static_cast<unsigned int>(length));
    for (size_t i = 0; i < length; ++i) {
        Serial.printf("%02X ", data[i]);
    }
    Serial.println();

    Serial.printf("[MAIN-BLE] RX <- %s\n", payload.c_str());

   
    if (payload.startsWith("sec2 ")) {
        Serial.printf("SEC %s\n", payload.substring(5).c_str());
    }
}

bool sendCommand(const char *command) {
    if (s_secRx == nullptr) {
        return false;
    }

    Serial.printf("[MAIN-BLE] TX -> %s\n", command);
    const bool ok = s_secRx->writeValue(reinterpret_cast<const uint8_t *>(command), strlen(command), true);
    if (!ok) {
        Serial.printf("[MAIN-BLE] TX failed for %s\n", command);
    }
    return ok;
}

class ClientCallbacks : public NimBLEClientCallbacks {
    void onDisconnect(NimBLEClient *client) override {
        (void)client;
        Serial.println("[MAIN-BLE] Disconnected, rescanning");
        setLostState(-1);
    }
};

class ScanCallbacks : public NimBLEAdvertisedDeviceCallbacks {
    void onResult(NimBLEAdvertisedDevice *advertisedDevice) override {
        if (s_targetDevice != nullptr) {
            return;
        }

        const bool nameMatch = advertisedDevice->haveName() &&
                               advertisedDevice->getName() == kTargetName;
        const bool serviceMatch = advertisedDevice->isAdvertisingService(NimBLEUUID(kServiceUuid));

        if (!nameMatch && !serviceMatch) {
            return;
        }

        s_targetDevice = new NimBLEAdvertisedDevice(*advertisedDevice);
        NimBLEDevice::getScan()->stop();
        Serial.println("[MAIN-BLE] Found secondary band, connecting...");
    }
};

static ScanCallbacks s_scanCallbacks;

bool discoverAndPrepare() {
    NimBLERemoteService *service = s_client->getService(kServiceUuid);
    if (service == nullptr) {
        Serial.println("[MAIN-BLE] Service discovery failed");
        return false;
    }

    s_secRx = service->getCharacteristic(kSecRxUuid);
    s_secTx = service->getCharacteristic(kSecTxUuid);

    if (s_secRx == nullptr || s_secTx == nullptr) {
        Serial.println("[MAIN-BLE] Characteristic discovery failed");
        return false;
    }

    if (!s_secRx->canWrite()) {
        Serial.println("[MAIN-BLE] Secondary RX characteristic is not writable");
        return false;
    }

    Serial.println("[MAIN-BLE] Service/char discovery OK");

    if (!s_secTx->canNotify()) {
        Serial.println("[MAIN-BLE] Secondary TX characteristic does not support notifications");
        return false;
    }

    if (!s_secTx->subscribe(true, onSecondaryNotify)) {
        Serial.println("[MAIN-BLE] Failed to enable notifications");
        return false;
    }

    s_notificationsEnabled = true;
    Serial.println("[MAIN-BLE] Notifications enabled");
    return true;
}

bool connectToSecondary() {
    if (s_targetDevice == nullptr) {
        return false;
    }

    if (s_client == nullptr) {
        s_client = NimBLEDevice::createClient();
        s_client->setClientCallbacks(new ClientCallbacks(), false);
        s_client->setConnectionParams(12, 12, 0, 51);
        s_client->setConnectTimeout(5);
    }

    clearSessionFlags();

    if (!s_client->connect(s_targetDevice, false)) {
        Serial.println("[MAIN-BLE] Connection attempt failed");
        return false;
    }

    Serial.println("[MAIN-BLE] Connected");

    if (!discoverAndPrepare()) {
        s_client->disconnect();
        return false;
    }

    if (!sendCommand("hello")) {
        return false;
    }

    sendCommand("ping");
    sendCommand("status");
    s_readySinceMs = millis();
    s_lastTestCommandMs = s_readySinceMs;

    return true;
}

void startScan() {
    NimBLEScan *scan = NimBLEDevice::getScan();
    clearTarget();
    scan->stop();
    scan->setAdvertisedDeviceCallbacks(&s_scanCallbacks, false);
    scan->setInterval(45);
    scan->setWindow(15);
    scan->setActiveScan(true);
    scan->start(0, nullptr, false);
    Serial.println("[MAIN-BLE] Scanning...");
}

} // namespace

void initBleClient() {
    Serial.println("[MAIN-BLE] Initializing BLE client");
    NimBLEDevice::init("Twyst-Main-Band");
    NimBLEDevice::setPower(ESP_PWR_LVL_P9);
    s_state = MainBleState::Idle;
}

void bleClientLoop() {
    const unsigned long nowLink = millis();
    if (nowLink - s_lastLinkStatusMs >= 1000) {
        s_lastLinkStatusMs = nowLink;
        printLinkStatus();
    }

    switch (s_state) {
        case MainBleState::Idle:
            startScan();
            s_state = MainBleState::Scanning;
            break;

        case MainBleState::Scanning:
            if (s_targetDevice != nullptr) {
                s_state = MainBleState::Connecting;
            }
            break;

        case MainBleState::Connecting:
            if (connectToSecondary()) {
                clearTarget();
                s_state = MainBleState::Ready;
                s_disconnected = false;
                s_disconnectReason = 0;
            } else {
                setLostState(-1);
            }
            break;

        case MainBleState::Ready:
            if (s_disconnected || s_client == nullptr || !s_client->isConnected()) {
                Serial.println("[MAIN-BLE] Disconnected, rescanning");
                setLostState(s_disconnectReason);
                break;
            }

            if (s_notificationsEnabled) {
                const unsigned long now = millis();
                if (now - s_lastTestCommandMs >= 5000) {
                    s_lastTestCommandMs = now;
                    sendCommand("ping");
                }
            }
            break;

        case MainBleState::Lost:
            if (millis() - s_lostSinceMs >= 1000) {
                s_disconnected = false;
                s_disconnectReason = 0;
                s_readySinceMs = 0;
                s_lastTestCommandMs = 0;
                startScan();
                s_state = MainBleState::Scanning;
            }
            break;
    }
}

bool bleSendCommand(const String &command) {
    return sendCommand(command.c_str());
}

bool bleSecondaryBandConnected() {
    return secondaryConnected();
}