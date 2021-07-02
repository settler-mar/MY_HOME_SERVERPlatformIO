String narodmon_list[10];
byte narodmon_cnt = 0;
void narodmon_send();
TickerM timerNarodmon(narodmon_send, 1200000);

void narodmon_pub(String addr, String val)
{
  for (byte i = 0; i < narodmon_cnt; i++)
  {
    if (narodmon_list[i] == addr)
      return;
  }
  narodmon_list[narodmon_cnt] = addr;
  narodmon_cnt++;
  addAddrArhive(addr, false, val);
}

void narodmon_send(String addr, String val)
{
  WiFiClient client;
  String buf = "#" + GetNmName() + "\r\n"; // заголовок
  buf = buf + "#";
  buf = buf + addr;               // адрес датчика
  buf = buf + "#" + val + "\r\n"; //и значение
  buf = buf + "##\r\n";           // закрываем пакет

  to_debug(3, buf);
  if (!client.connect("narodmon.com", 8283))
  { // попытка подключения
    to_debug(3, "narodmon connection failed");
    return; // не удалось;
  }
  else
  {
    client.print(buf); // и отправляем данные
    while (client.available())
    {
      String line = client.readStringUntil('\r'); // если что-то в ответ будет - все в Serial
      if (line.length() > 3)
      {
        to_debug(2, "narodmon", line);
      }
    }
  }
}

void narodmon_send()
{
  for (byte i = 0; i < narodmon_cnt; i++)
  {
    String val = getAddrArhive(narodmon_list[i]);
    narodmon_send(narodmon_list[i], val);
  }
}
