class OWModule
{
public:
  OWModule(OneWire, byte *, JsonVariant);

  OWModule *next() { return _next; }
  void next(OWModule *r) { _next = r; };

  bool is_this(byte *);                     //Проверяет этот ли это чип
  void selectThis();                        //Выбравть чип
  void getAddr(JsonVariant &);              //получение в JSON адреса
  byte getAddr(byte i) { return addr[i]; }; //получение одного байта
  byte *getAddr() { return addr; };         //получение адресса ввиде массива

  //Функции для чипов
  inline virtual void setParamsServer(){};                                 //получить данные для чипа с POST запроса
  inline virtual void val(JsonVariant &){};                                //получить данные для чипа с POST запроса
  inline virtual void configParams(JsonVariant &c, byte is_local = 255){}; //параметры чипа для формы
  inline virtual void saveParams(File){};                                  //сохранить текущие параметры чипа в фаил
  inline virtual void loop(){};                                            //Оснонвой цикл программы
  inline virtual void mqttIn(String mqtt_full, String mqtt08, byte j, String val_s){};
  inline virtual void addrIn(String addr_full, String val_s, String addr08, byte j){};

  //Ретранслируем работу с портом
  byte ds_read() { return ds.read(); };
  void ds_write(byte d) { ds.write(d); }
  void ds_write(byte d, byte t) { ds.write(d, t); }

private:
  OWModule *_next = nullptr;

  OneWire ds;
  byte addr[8];
};
