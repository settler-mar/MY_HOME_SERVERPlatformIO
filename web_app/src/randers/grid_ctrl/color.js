import ws from '../../ws.js';
import { color_check } from '../custom_elements/color_check.js';

export function color_ctl(parent, el) {
  color_check(parent, el.val, null, el.type == 'in.color' ? true : false, el.code);


}