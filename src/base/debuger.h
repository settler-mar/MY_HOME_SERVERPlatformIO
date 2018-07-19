void to_debug(int lavel,String txt, String param){
  if(lavel<=debug_lavel)return;

  Serial.print(txt);
  Serial.print("    ");
  Serial.println(param);
}

void to_debug(int lavel,String txt, unsigned char param){
  if(lavel<=debug_lavel)return;

  Serial.print(txt);
  Serial.print(" ");
  Serial.println(param);
}

void to_debug_process(int lavel){
  if(lavel<=debug_lavel)return;
  Serial.print(".");
}

void to_debug(int lavel,String txt){
    to_debug( lavel, txt, "");
}

void to_debug(){
    to_debug( 3, "", "");
}

void to_debug(int lavel){
    to_debug( lavel, "", "");
}
