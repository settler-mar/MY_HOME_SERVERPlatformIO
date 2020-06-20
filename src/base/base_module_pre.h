class BaseModule;

void loopModel(BaseModule* );
void loopModelFast(BaseModule* );
void navModel(BaseModule* ,JsonVariant );
bool httpModel(BaseModule* , String );
void valModel(BaseModule* ,JsonVariant );
void pub_value(String,String);
void pub_value(String,byte,String);
void pub_value(String addr,float val){
  pub_value(addr,String(val));
};
void pub_value(String addr,unsigned char val){
  pub_value(addr,255,String(val));
}
void pub_value(String addr,int val){
  pub_value(addr,255,String(val));
}
void DataSet(BaseModule*, String, String, String, byte);

BaseModule*  _firstModel=nullptr;
BaseModule*  _lastModel=nullptr;
