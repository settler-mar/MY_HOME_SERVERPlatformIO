'use strict';
const assert=require('assert');
const fs=require('fs');
const vm=require('vm');
const path=require('path');
const source=fs.readFileSync(path.join(__dirname,'background.js'),'utf8');
let stored={}, currentAlarm=null, calls=[], result={status:'BUSY',reason:'active'}, sendResult={status:'SENT',reason:'accepted'};
const event=()=>({cb:null,addListener(cb){this.cb=cb;}});
const chrome={storage:{local:{async get(){return JSON.parse(JSON.stringify(stored));},async set(v){stored=JSON.parse(JSON.stringify(v));}}},
 action:{onClicked:event(),async setBadgeText(){},async setBadgeBackgroundColor(){},async setTitle(){}},
 alarms:{onAlarm:event(),async create(name,p){currentAlarm={name,p};},async clear(){currentAlarm=null;},async get(){return currentAlarm;}},
 runtime:{onStartup:event(),onInstalled:event()}, tabs:{async sendMessage(tab,msg){calls.push(msg);if(msg.type==='CHECK')return result;if(sendResult instanceof Error)throw sendResult;return sendResult;}}};
vm.runInNewContext(source,{chrome,Promise,Date,Number});
const settle=()=>new Promise(resolve=>setTimeout(resolve,5));
(async()=>{
 await settle();assert.equal(stored.watchdog.enabled,false);
 chrome.action.onClicked.cb({id:42});await settle();assert.equal(currentAlarm.p.periodInMinutes,2);assert.equal(stored.watchdog.status,'BUSY');assert.equal(calls.filter(c=>c.type==='SEND').length,0);
 result={status:'READY',key:'r1'};chrome.alarms.onAlarm.cb({name:currentAlarm.name});await settle();assert.equal(stored.watchdog.status,'SENT');assert.equal(stored.watchdog.lastAttempt,'r1');assert.equal(calls.filter(c=>c.type==='SEND').length,1);
 result={status:'WAIT',reason:'already sent'};chrome.alarms.onAlarm.cb({name:currentAlarm.name});await settle();assert.equal(stored.watchdog.status,'WAIT');assert.equal(calls.filter(c=>c.type==='SEND').length,1);
 result={status:'READY',key:'r2'};sendResult=new Error('lost response');chrome.alarms.onAlarm.cb({name:currentAlarm.name});await settle();assert.equal(stored.watchdog.enabled,false);assert.equal(stored.watchdog.lastAttempt,'r2');assert.equal(currentAlarm,null);
 result={status:'WAIT',reason:'already sent'};chrome.action.onClicked.cb({id:42});await settle();assert.equal(stored.watchdog.enabled,true);assert.equal(stored.watchdog.lastAttempt,'r2');
 chrome.action.onClicked.cb({id:42});await settle();assert.equal(stored.watchdog.status,'OFF');assert.equal(currentAlarm,null);
 console.log('6 background scenarios passed');
})().catch(e=>{console.error(e);process.exitCode=1;});
