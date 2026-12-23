#ifndef MY_HOME_BOOT_RECOVERY_H
#define MY_HOME_BOOT_RECOVERY_H

#include "boot_stage.h"

enum RecoveryMode : uint8_t {
  RECOVERY_START, RECOVERY_SUPERVISOR, RECOVERY_ACTIVE, RECOVERY_TRIAL
};

struct RecoveryRecord {
  uint32_t format;
  uint8_t failures, mode, stage, reason;
  uint32_t checksum;
};

constexpr uint32_t recoveryFormat = 0x42520001;
RTC_NOINIT_ATTR static volatile RecoveryRecord recoveryRecord;
static uint32_t recoveryStage, recoveryReason;
static bool recoverySerialOnly;
static uint8_t recoveryFailures;

static uint32_t recoveryChecksum(uint8_t failures, uint8_t mode, uint8_t stage, uint8_t reason) {
  const uint32_t state = failures | (uint32_t(mode) << 8) |
                         (uint32_t(stage) << 16) | (uint32_t(reason) << 24);
  return ((recoveryFormat ^ bootStageImage) * 16777619u) ^ state;
}

static void recoverySave(RecoveryMode mode) {
  recoveryRecord.format = 0;
  if (!bootStageImage) return;
  __atomic_thread_fence(__ATOMIC_SEQ_CST);
  recoveryRecord.failures = recoveryFailures;
  recoveryRecord.mode = mode;
  recoveryRecord.stage = recoveryStage;
  recoveryRecord.reason = recoveryReason;
  recoveryRecord.checksum = recoveryChecksum(recoveryFailures, mode, recoveryStage, recoveryReason);
  __atomic_thread_fence(__ATOMIC_SEQ_CST);
  recoveryRecord.format = recoveryFormat;
}

static bool recoveryInit() {
  const uint8_t failures = recoveryRecord.failures;
  const uint8_t mode = recoveryRecord.mode;
  const uint8_t stage = recoveryRecord.stage;
  const uint8_t reason = recoveryRecord.reason;
  const auto reset = esp_reset_reason();
  recoveryFailures = 0;
  recoveryStage = recoveryReason = 0;
  recoverySerialOnly = false;
  // bootStageInit уже проверил тип сброса, образ и целостность этапа.
  if (previousBootStage && recoveryRecord.format == recoveryFormat &&
      mode <= RECOVERY_TRIAL && failures <= 3 &&
      recoveryRecord.checksum == recoveryChecksum(failures, mode, stage, reason)) {
    if (reset == ESP_RST_SW && mode == RECOVERY_TRIAL) {
      // Первая авария пробного запуска сразу вернёт режим восстановления.
      recoveryFailures = 2;
    } else if (reset != ESP_RST_SW || mode == RECOVERY_SUPERVISOR) {
      recoverySerialOnly = mode == RECOVERY_ACTIVE || mode == RECOVERY_TRIAL;
      recoveryFailures = failures < 3 ? failures + 1 : 3;
      recoveryStage = recoverySerialOnly ? stage : previousBootStage;
      recoveryReason = recoverySerialOnly ? reason : uint32_t(reset);
    }
  }
  const bool active = recoveryFailures == 3;
  recoverySave(active ? RECOVERY_ACTIVE : RECOVERY_START);
  return active;
}

static void recoveryTrial() {
  recoverySave(RECOVERY_TRIAL);
}

static void recoveryStable() {
  recoveryRecord.format = 0;
  recoveryFailures = 0;
}

static void recoverySupervisorReset() {
  if (recoveryRecord.format == recoveryFormat) recoverySave(RECOVERY_SUPERVISOR);
}

#endif
