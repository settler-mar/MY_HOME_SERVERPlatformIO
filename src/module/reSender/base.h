class ReSenderMod{
    public:
    ReSenderMod(JsonVariant param, byte i);
    ~ReSenderMod() {if(_next){delete _next;}};
    void loop() {};
    void start(){};
    void init(){};

    ReSenderMod *next() { return _next; }
    void next(ReSenderMod *r){_next = r;}

    String getAddr(){return addr;}
    byte getMode(){return mode;}
    String getParams(){return "";}
    byte getIndex(){return index;}

  private:
    ReSenderMod *_next = nullptr;
    String addr = "";
    byte mode = 0;
    byte index = 0;
};

ReSenderMod::ReSenderMod(JsonVariant param, byte i) {
  addr = param["addr"].as<String>();
  index = i;
  serializeJsonPretty(param, Serial);
};

void ReSenderLoop(ReSenderMod *r){
  if (not r) return;
  r->loop();
  ReSenderLoop(r->next());
}