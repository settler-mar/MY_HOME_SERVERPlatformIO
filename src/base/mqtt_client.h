bool mqtt_connect = false;
unsigned long mqtt_last_connect_attempt = 0;
unsigned long mqtt_reconnect_interval = MQTT_RECONNECT_INTERVAL_MS;
#ifndef MQTT_BUFFER_SIZE
#define MQTT_BUFFER_SIZE 128
#endif
MQTTClient mqtt(MQTT_BUFFER_SIZE);

void updateMQTT(String mqtt_str, String val_s)
{
  int i = 0;
  byte val;
  String mqtt_str08 = "";
  val = StringToInt(val_s);
  byte j = mqtt_str.lastIndexOf("/");

  if (j > 0 && mqtt_str.length() - 4 < j)
  { // что б ограничить 2-мя знаками
    mqtt_str08 = mqtt_str.substring(0, j);
    j = StringToInt(mqtt_str.substring(j + 1));
  }
  else
  {
    j = -1;
  }
  DataSetStart("m" + mqtt_str, val_s, "m" + mqtt_str08, j);
}

void mqtt_pub(String mqtt_addr, String data)
{
  if (mqtt_addr.length() < 5)
    return;
  if (start_init)
    return;
  // to_debug(2,mqtt_addr,data);
  if (mqtt_connect)
  {
    mqtt.publish(mqtt_addr, data);
  }
}

void mqtt_pub_retained(String mqtt_addr, String data)
{
  if (mqtt_addr.length() < 5)
    return;
  if (start_init)
    return;
  if (mqtt_connect)
  {
    mqtt.publish(mqtt_addr, data, true, 0);
  }
}

void messageReceived(String &topic, String &payload)
{
  // to_debug(2,"incoming: "+topic,payload);
  updateMQTT(topic, payload);
}

void mqtt_subscribe()
{
  to_debug(2);
  to_debug(2, "Mqtt subscribe:");
  for (int i = 0; i < mqtt_count; i++)
  {
    to_debug(2, String(i) + ") ", mqtt_output[i]);

    if (mqtt_output[i].length() > 2 && mqtt_connect)
    {
      mqtt.subscribe(mqtt_output[i]);
    }
  }
  if (config.mqtt_topic_on_connect != "")
  {
    // send ip to mqtt
    mqtt.publish(config.mqtt_topic_on_connect + "/" + config.name, config.my_ip);
  }
  to_debug(2);
  subsribe = 1;
}

void mqtt_init()
{
  subsribe = 0;
  mqtt_last_connect_attempt = millis();

  to_debug(3);

  const char *n;
  if (config.name != "")
  {
    n = StringToChar(config.name);
    to_debug(3, "MQTT cient name: ", config.name);
  }
  else
  {
    String n1 = String(config.my_ip);
    n = StringToChar(n1);
    to_debug(3, "MQTT cient name: ", n1);
  }

  const char *mqtt_server = StringToChar(config.mqtt_server);
  to_debug(3, "MQTT init to server: ", mqtt_server);
  mqtt.begin(mqtt_server, espClient);
  mqtt.onMessage(messageReceived);

  if (config.mqtt_user != "")
  {
    const char *mqtt_user = StringToChar(config.mqtt_user);
    if (config.mqtt_pass != "")
    {
      const char *mqtt_pass = StringToChar(config.mqtt_pass);
      mqtt.connect(n, mqtt_user, mqtt_pass);
    }
    else
    {
      mqtt.connect(n, mqtt_user);
    }
  }
  else
  {
    mqtt.connect(n);
  }
  mqtt_connect = mqtt.connected();
  if (mqtt_connect)
  {
    mqtt_reconnect_interval = MQTT_RECONNECT_INTERVAL_MS;
  }
  to_debug(3);
}

void mqtt_add_out(String txt)
{
  if (txt.length() < 4)
    return;
  Serial.print("Subscribe add: ");
  Serial.println(txt);
  for (int i = 0; i < mqtt_count; i++)
  {
    if (mqtt_output[i] == txt)
    {
      return;
    }
  }
  if (mqtt_count >= COUNT(mqtt_output))
  {
    to_debug(2, "MQTT subscription limit reached", String(COUNT(mqtt_output)));
    return;
  }
  mqtt_output[mqtt_count] = txt;
  if (mqtt_connect && txt.length() > 2)
  {
    mqtt.subscribe(txt);
  }
  mqtt_count++;
  return;
}
