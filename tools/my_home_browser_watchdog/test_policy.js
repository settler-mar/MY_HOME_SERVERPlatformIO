'use strict';
const assert=require('assert');
const {decide,target}=require('./policy.js');
const base={target:true,active:false,dialog:false,draft:false,idle:true,key:'r1',finalAfterUser:true,finalText:'Продолжаю.',priorWatchdog:false,lastAttempt:null};
const cases=[
  [{},'READY'],[{target:false},'STOP'],[{active:true},'BUSY'],[{draft:true},'WAIT'],
  [{dialog:true},'WAIT'],[{idle:false},'WAIT'],[{key:null},'WAIT'],[{finalAfterUser:false},'WAIT'],
  [{lastAttempt:'r1'},'WAIT'],[{finalText:'Факты\nWATCHDOG: DONE'},'STOP'],
  [{finalText:'Факты\nWATCHDOG: BLOCKED'},'STOP'],[{priorWatchdog:true},'STOP'],
  [{priorWatchdog:true,finalText:'Факты\nWATCHDOG: CONTINUE'},'READY']
];
for(const [patch,expected] of cases) assert.equal(decide(Object.assign({},base,patch)).status,expected);
const path='/g/g-p-7af09a54f8808191b467e529fee705ef/c/6b32cb4f-ae30-83eb-832b-b441f0077bf5';
assert(target('https://chatgpt.com',path,'Ночная приёмка MY_HOME 3.10.2'));
assert(target('https://chatgpt.com',path.replace('ef/c/','ef-my-home/c/'),'Ночная приёмка MY_HOME 3.10.2'));
assert(!target('https://chatgpt.com',path+'1','Ночная приёмка MY_HOME 3.10.2'));
assert(!target('https://chatgpt.com',path,''));
assert.equal(decide(Object.assign({},base,{finalText:'Реальный блокер\nНужен запуск'})).status,'STOP');
assert(!target('https://example.com',path,'Ночная приёмка MY_HOME 3.10.2'));
console.log(`${cases.length+6} policy tests passed`);
