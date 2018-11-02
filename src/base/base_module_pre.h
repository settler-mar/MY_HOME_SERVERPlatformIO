class BaseModule;

void loopModel(BaseModule* );
void loopModelFast(BaseModule* );
void navModel(BaseModule* ,JsonVariant );
bool httpModel(BaseModule* , String );
void valModel(BaseModule* ,JsonVariant );
void MQTTInModel(BaseModule*,String,String,byte,String);
void ModelSetLocal(BaseModule*,String,String,String,byte);
void pub_value(String,float);

BaseModule*  _firstModel=nullptr;
BaseModule*  _lastModel=nullptr;
