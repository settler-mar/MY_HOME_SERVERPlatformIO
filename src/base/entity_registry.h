#ifndef ENTITY_REGISTRY_H
#define ENTITY_REGISTRY_H

#include <Arduino.h>
#include <ArduinoJson.h>

/**
 * Transport-agnostic entity description and event hooks.
 *
 * Modules describe their data points (sensor/switch/cover/…) through Entity
 * records. Transport bridges (HA Discovery over MQTT today, a future REST or
 * websocket API) subscribe to the hooks and publish/serve those entities
 * according to their own conventions. This way:
 *
 *   - a module never knows about MQTT topics outside its own `state_topic`
 *     field, and never knows about HA-specific payload fields;
 *   - swapping the transport (MQTT → REST, HA Discovery → something else)
 *     doesn't require touching module code;
 *   - a new bridge attaches to the hooks and translates incoming events.
 *
 * Descriptions are forwarded immediately and are not retained here. The
 * active bridge owns any index it needs. `state_topic` is kept as a generic
 * "where this entity's value lives"
 * handle. For the MQTT bridge it is the retained value topic; a REST bridge
 * could use it as the resource id.
 */

struct Entity
{
  String code;                // unique object_id (also the WEB-UI "code")
  String component;           // sensor / binary_sensor / switch / cover / button / ...
  String name;                // human readable
  String unit;                // "°C", "atm", …
  String device_class;        // HA-compatible class ("temperature", …) — optional
  String state_class;         // "measurement" / "total_increasing" — optional
  String device_id;           // grouping id (same across entities of one physical device)
  String device_name;         // grouping label
  String state_topic;         // where current value is published (MQTT today, URL tomorrow)
  String command_topic;       // optional — for writable entities
  String availability_topic;  // optional
  String availability_on;     // defaults to "online" when availability_topic is set
  String availability_off;    // defaults to "offline" when availability_topic is set
  String parent_code;         // optional — path hint for grouping in WEB UI
  // Component-specific extras — tiny JSON object serialized to string. Keeps
  // the registry schema stable while letting cover-like components carry
  // their position/payload topics. Empty string = no extras.
  String extras_json;
  bool present = true;        // false after remove(); kept so bridges can emit "offline"
};

/**
 * Bridges (HA Discovery, future REST / websocket) attach themselves here.
 * Hook signature stays plain-C to avoid pulling in <functional> on the ESP.
 */
typedef void (*EntityHook)(const Entity &);
EntityHook entityOnAdd = nullptr;
EntityHook entityOnRemove = nullptr;

/** Primary API — modules call this to publish an entity through the active bridge. */
inline void entityExpose(const Entity &e)
{
  if (entityOnAdd) entityOnAdd(e);
}

/** Mark an entity as gone (device disconnected, config changed, …). */
inline void entityWithdraw(const String &code, const String &component = "sensor")
{
  if (!entityOnRemove) return;
  Entity entity;
  entity.code = code;
  entity.component = component;
  entity.present = false;
  entityOnRemove(entity);
}

#endif
