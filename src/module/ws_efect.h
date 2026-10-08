
/**
 * ws_efect module.  WS2812 strip effects.
 *
 * @generated-doc — regenerate with `python3 dev_tool/add_module_docs.py`
 */

void WS2812Model::ws_efect_run(boolean is_big) {
  uint32_t color;
  int i;
  color = color_wheel(ws_sel_color);

  if (ws_step_cnt >= cnt) {
    ws_step_cnt = 0;
    ADDCounter();
    if (state == 0) {
      setAllColor(BLACK);
      pixels.show();
      return;
    }  
}i = ws_step_cnt % cnt;

//to_debug(3,"ws_step_cnt",ws_step_cnt);
//to_debug(3,"i",i);

  ws_sel_color = ws_sel_color + 2;
  if (ws_sel_color > 255) {
    ws_sel_color -= 255;
  }

  setPixelColor(i, color);
  if (i == 0) {
    i = cnt - 1;
  }
  else {
    i = i - 1;
  }if (is_big) {
    setPixelColor(i, BLACK);
  }pixels.show();
}

void WS2812Model::ws_efect_add(boolean is_big) {
  uint32_t color;
  int i;

  ws_sel_color = (cnt - ws_sel_color_cnt + 1) * DK;
  color = color_wheel(ws_sel_color);

  i = ws_step_cnt % (cnt - ws_sel_color_cnt);
  if (i == cnt - ws_sel_color_cnt - 1) {
    ws_sel_color_cnt++;
    ws_step_cnt = 0;
    if (ws_sel_color_cnt == cnt - 1) {
      ws_sel_color_cnt = 0;
      ADDCounter();
    }  
}

  ws_sel_color = ws_sel_color + 8;
  if (ws_sel_color > 255) {
    ws_sel_color = -1;
  }

  setPixelColor(i, color);
  if (i == 0) {
  }
  else {
    i = i - 1;
    setPixelColor(i, BLACK);
  }

  pixels.show();
}

void WS2812Model::ws_efect_raduga() {
  byte i, col;
  ws_sel_color = ws_sel_color + 1;
  if (ws_sel_color > 255) {
    ws_sel_color -= 255;
  }

  for (i = 0; i < cnt; i++) {
    col = ws_sel_color + i * DK;
    setPixelColor(i, color_wheel(col));
  }

  pixels.show();
  ADDCounter();
}

void WS2812Model::ws_efect_flash_raduga(boolean is_big) {
  uint32_t color;
  int i;

  color = color_wheel(ws_sel_color);

  i = ws_step_cnt % cnt;

  if (is_big) {
    setPixelColor(i, WHITE);
    if (i == 0) {
      setPixelColor(cnt - 1, color);
      ws_sel_color = ws_sel_color + 145;
      if (ws_sel_color > 255) {
        ws_sel_color = ws_sel_color - 255;
      }    ADDCounter();
    }
    else {
      i = i - 1;
      setPixelColor(i, color);
    }  
}
  else {
    if (ws_micro_step_cnt % 2 == 0) {
      setPixelColor(i, BLACK);
    }
    else {
      setPixelColor(i, WHITE);
    }  
}pixels.show();
}

void WS2812Model::ws_efect_rnd() {
  int i = random(0, cnt);
  uint32_t color = color_wheel(ws_sel_color);
  setPixelColor(i, color);
  ws_sel_color = ws_sel_color + 145;
  if (ws_sel_color > 255) {
    ws_sel_color = ws_sel_color - 255;
  }pixels.show();
  ADDCounter();
}

void WS2812Model::ws_efect_candy(boolean is_big) {
  uint32_t color;

  color = color_wheel_br(ws_sel_color, ws_effect_cnt2 * 255 / step_d);
  setPixelColor(ws_effect_cnt, color);
  pixels.show();

  if (ws_effect_cnt2 >= step_d) {
    ws_effect_cnt2 = 0;
    ws_effect_cnt++;
  }
  else {
    ws_effect_cnt2++;
  }if (ws_effect_cnt >= cnt) {
    ADDCounter();
    ws_effect_cnt = 0;
    ws_sel_color = ws_sel_color + 48;
    if (ws_sel_color > 255) {
      ws_sel_color = 0;
    }  
}
}

void WS2812Model::ws_efect_wave(boolean is_big) {
  if (!is_big)
    return;
  uint32_t color;

  color = wave_color(dim_step);
  if (dir) {
    pixels.addFirst(color);
  }
  else {
    pixels.addLast(color);
  }pixels.show();
}