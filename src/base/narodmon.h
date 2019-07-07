void narodmon_pub(String addr,String val){
  WiFiClient client;
  String buf = "#" + GetNmName()+ "\r\n"; // заголовок
  buf = buf + "#";
  buf = buf + addr; // адрес датчика
  buf = buf + "#" + val + "\r\n"; //и значение
  buf = buf + "##\r\n"; // закрываем пакет

  to_debug(3,buf);
  if (!client.connect("narodmon.com", 8283)) { // попытка подключения
    to_debug(3,"narodmon connection failed");
    return; // не удалось;
  } else
    {
      client.print(buf); // и отправляем данные
      while (client.available()) {
        String line = client.readStringUntil('\r'); // если что-то в ответ будет - все в Serial
        if(line.length()>3){
          to_debug(2,"narodmon",line);   
        }   
      }
    }
}