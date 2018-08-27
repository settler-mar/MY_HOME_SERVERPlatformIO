var ws=new WebSocket('ws://'+location.hostname+':81');
ws.onopen = function () {
  console.log('WebSocket Connect');
};
ws.onerror = function (error) {
  console.log('WebSocket Error ', error);
};
ws.onmessage = function (e) {
  console.log('Server: ', e.data);
  var t=e.data.split('#');
  val=parseFloat(t[1]);
  if(isNaN(val)){
    val=t[1];  
  }
  t=t[0];
  var els=document.querySelectorAll('[update="'+t+'"]');
  for(var i=0;i<els.length;i++){
    el=els[i];
    if(el.tagName=="SPAN"){
      if(el.hasClass('progressbar')){
        min=el.getAttribute('min');
        max=el.getAttribute('max');
        v=100*(val-min)/(max-min);
        if(v<0)v=0;
        if(v>100)v=100;
        if(el.children[0].classList.value=='ctrl'){
          el.children[1].style.width=v.toFixed(2)+"%";
        }else{
          el.children[0].style.width=v.toFixed(2)+"%";
        }
      }else{
        el.innerText=val;
      }
    }
    if(el.tagName=="INPUT"){
      if(el.type=="checkbox" || el.type=="radio"){
        el.checked=(val!=0);
      }else{
        el.value=val;
      }
    }
  }
};
ws.onclose = function () {
  console.log('WebSocket connection closed');
};