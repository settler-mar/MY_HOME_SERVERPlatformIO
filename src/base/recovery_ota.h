#ifndef MY_HOME_RECOVERY_OTA_H
#define MY_HOME_RECOVERY_OTA_H

#include <Update.h>
#include <esp_random.h>
#include <mbedtls/pk.h>
#include <mbedtls/sha256.h>
#include <recovery_key.h>

#ifdef RECOVERY_CURTAIN_BENCH
static const char recoveryTarget[] = "MY_HOME_RECOVERY:" CONFIG_FILE "_recovery";
#else
static const char recoveryTarget[] = "MY_HOME_RECOVERY:" CONFIG_FILE;
#endif

static char recoveryNonce[33];
static uint32_t recoveryIssued;
static bool recoveryWriting, recoveryAccepted;

static void recoveryChallenge() {
  for (unsigned i = 0; i < 4; ++i)
    snprintf(recoveryNonce + i * 8, 9, "%08x", unsigned(esp_random()));
  recoveryIssued = millis();
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "text/plain", String(recoveryTarget) + " " + recoveryNonce);
}

static bool recoveryVerify(size_t size, const String &digest) {
  if (!recoveryNonce[0] || millis() - recoveryIssued >= 30000 ||
      digest.length() != 64 || !size) return false;
  char message[192];
  int length = snprintf(message, sizeof(message), "%s %s %u %s", recoveryTarget,
                        recoveryNonce, unsigned(size), digest.c_str());
  recoveryNonce[0] = 0;
  if (length <= 0 || size_t(length) >= sizeof(message)) return false;

  const String encoded = server.header("X-Auth");
  unsigned char signature[72], hash[32];
  if (!encoded.length() || encoded.length() > sizeof(signature) * 2 || encoded.length() % 2)
    return false;
  if (mbedtls_sha256((const unsigned char *)message, length, hash, 0)) return false;
  for (unsigned i = 0; i < encoded.length(); ++i) {
    char c = encoded[i];
    if (c >= '0' && c <= '9') c -= '0';
    else if (c >= 'a' && c <= 'f') c -= 'a' - 10;
    else return false;
    if (i % 2) signature[i / 2] |= c;
    else signature[i / 2] = c << 4;
  }
  mbedtls_pk_context key;
  mbedtls_pk_init(&key);
  bool valid = mbedtls_pk_parse_public_key(&key, recoveryPublicKey, sizeof(recoveryPublicKey)) == 0 &&
               mbedtls_pk_verify(&key, MBEDTLS_MD_SHA256, hash, sizeof(hash),
                                 signature, encoded.length() / 2) == 0;
  mbedtls_pk_free(&key);
  return valid;
}

static void recoveryReceive() {
  if (!server.hasRaw()) {
    server.client().stop();
    return;
  }
  HTTPRaw &data = server.raw();
  if (data.status == RAW_START) {
    recoveryAccepted = false;
    if (recoveryWriting) Update.abort();
    recoveryWriting = false;
    const long size = server.header("Content-Length").toInt();
    const String digest = server.header("X-SHA256");
    if (server.header("Content-Type") != "application/octet-stream" || size <= 0 ||
        !recoveryVerify(size, digest) || !Update.begin(size, U_FLASH)) {
      // Иначе WebServer продолжит читать тело запроса до конца.
      server.client().stop();
      return;
    }
    if (!Update.setSHA256(digest.c_str())) {
      Update.abort();
      server.client().stop();
      return;
    }
    recoveryWriting = true;
    return;
  }
  if (!recoveryWriting) return;
  if (data.status == RAW_WRITE && millis() - recoveryIssued < 120000 &&
      Update.write(data.buf, data.currentSize) == data.currentSize) {
    supervisorFeedTask();
    return;
  }
  // SDK сверяет SHA-256 до смены загрузочного раздела.
  recoveryAccepted = data.status == RAW_END && Update.end();
  if (!recoveryAccepted) {
    Update.abort();
    if (data.status == RAW_WRITE) server.client().stop();
  }
  recoveryWriting = false;
}

static void recoveryOtaInit() {
  static const char *headers[] = {"Content-Length", "Content-Type", "X-Auth", "X-SHA256"};
  server.collectHeaders(headers, 4);
  server.on("/recovery", HTTP_GET, recoveryChallenge);
  server.on("/recovery", HTTP_POST, []() {
    if (!server.hasRaw() || !recoveryAccepted) {
      server.send(403, "text/plain", "Update rejected");
      return;
    }
    recoveryAccepted = false;
    server.send(200, "text/plain", "Restart");
    delay(100);
    ESP.restart();
  }, recoveryReceive);
}

#endif
