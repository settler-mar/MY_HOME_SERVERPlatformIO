import M from '../../../docs/modbus-rtu/prototype/engine.js';

// Изолированная модель. Использует общий JSON-конструктор, а не отдельный UI.
// Карты и экземпляры хранятся отдельно от схемы страницы и результатов обмена.
const root = 'my_485_custom';
const storageKey = 'my-home.dev.modbus.v1';
const maxDevices = 16; // Общий лимит реестра MY_485; модель изолирована от остальных драйверов.
const pages = [root, root+'_scan', root+'_templates', root+'_template', root+'_device'];
const choices = values => Object.fromEntries(values.map(v => [v,String(v)]));
const input = (name,title,number) => ({type:'input',name,title,...(number ? {number} : {})});
const number = (name,title,min,max,step=1) => input(name,title,{min,max,step});
const select = (name,title,variant) => ({type:'select',name,title,variant});
const display = (name,title) => ({type:'text',name,title,readonly:true});
const hidden = name => ({type:'hidden',name,title:false});
const link = (name,title,description=name+'_text') => ({type:'href',name,title,description});
const button = (title,command,color) => ({type:'button',title:false,value:title,actionGroup:'Actions',vars:{command},...(color?{color}:{})});
const form = (title,data,sections=[]) => ({type:'form',title,submit:false,data:[hidden('ports_revision'),...data],...(sections.length?{sections}:{})});
const table = (name,title,data) => ({type:'table',name,title,data});
const navPath = '/nav_my_485_custom.json';
const submenu = [ ['RS-485','my_485'],['Devices',root],['Scanner',root+'_scan'],['Templates',root+'_templates'] ]
  .map(([title,page])=>({title,url:'/#'+page}));
const scanTable = (name,title,fields,target) => ({...table(name,title,[...fields,{type:'btn_action',name:'Add',thead:'Refresh',target,key:target,...(name==='found'?{disabledField:'configured',disabledText:'Added'}:{})}]),url:'/'+root+'_results_'+name});
const scanForm = (title,data,guardDrafts=['scan_device','scan_parameter'],sections=[]) => ({...form(title,data,sections),guardDrafts});
const compact = (title,fields) => [{title,fields,compact:true}];
const uartFields = (prefix='') => [select(prefix+'baudrate','Baud rate',choices(M.BAUDRATES)),
  select(prefix+'parity','Parity',{N:'None',E:'Even',O:'Odd'}),select(prefix+'stopBits','Stop bits',choices([1,2]))];
const parity = v => ({none:'N',even:'E',odd:'O'})[v] || v;
const escape = v => String(v ?? '').replace(/[&<>"']/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'})[c]);
const hash = (page,id,extra={}) => '#'+page+(id === undefined?'':':'+new URLSearchParams({id,...extra}).toString());
const fail = (test,msg) => { if (!test) throw Error(msg); };
const integer = (raw,min,max,title) => {
  const text = String(raw??'');
  const n = /^(?:0x[0-9a-f]+|\d+)$/i.test(text) ? Number(text) : NaN;
  fail(Number.isInteger(n)&&n>=min&&n<=max, 'Check '+title+'.');
  return n;
};
const finite = (raw,title) => { const n=String(raw??'').trim()===''?NaN:Number(raw); fail(Number.isFinite(n),'Check '+title+'.'); return n; };
const label = (raw,title,max=128) => { const v=String(raw??'').trim(); fail(v&&v.length<=max&&!/[\u0000-\u001f]/.test(v),'Check '+title+'.'); return v; };
const identifier = raw => { fail(typeof raw==='string' && /^[A-Za-z0-9][A-Za-z0-9_.-]{0,63}$/.test(raw),'Check ID.'); return raw; };
const variants = (raw,values,title) => { fail(values.includes(raw),'Check '+title+'.');return raw; };
const uart = (params,prefix='') => ({
  baudrate:variants(integer(params.get(prefix+'baudrate'),1200,115200,'baud rate'),M.BAUDRATES,'baud rate'),
  parity:variants(params.get(prefix+'parity'),['N','E','O'],'parity'),stopBits:integer(params.get(prefix+'stopBits'),1,2,'stop bits')
});
const parameterDefaults = {unit:'',access:'R',readFc:3,readReg:0,writeFc:6,writeReg:0,type:'U16',order:'ABCD',scale:1,offset:0,min:0,max:65535};
const parameterFields = () => [
  {type:'parent',title:'Parameter ID'},input('name','Name'),input('unit','Unit'),
  select('access','Access',{R:'Read only',RW:'Read and write',W:'Write only',OFF:'Off'}),
  select('readFc','Read FC',choices([1,2,3,4])),number('readReg','Read offset',0,65535),
  select('writeFc','Write FC',choices([5,6,16])),number('writeReg','Write offset',0,65535),
  select('type','Data type',choices(['BOOL','U16','S16','U32','S32','FLOAT32'])),
  select('order','Byte order',choices(['ABCD','BADC','CDAB','DCBA'])),
  input('scale','Scale',{step:'any'}),input('offset','Offset',{step:'any'}),
  input('min','Minimum',{step:'any'}),input('max','Maximum',{step:'any'})
];

let armed = new Set(), readings = new Map();
let scan = {first:1,last:16,device:{baudrate:9600,parity:'N',stopBits:1},results:[],summary:'Not scanned',
  address:1,regFirst:0,regLast:15,fc:3,register:{baudrate:9600,parity:'N',stopBits:1},registers:[],regSummary:'Not scanned'};

function initialState() { return {...M.createState(),revision:1}; }
function state() {
  const text = sessionStorage.getItem(storageKey);
  if (!text) return initialState();
  const s=JSON.parse(text);
  fail(s && Number.isSafeInteger(s.revision) && s.revision>0 && Array.isArray(s.templates) && Array.isArray(s.devices) &&
    s.templates.length<=M.LIMITS.templates && s.devices.length<=maxDevices,'Invalid stored configuration. Reset the model to discard it.');
  const ids=new Set(), addresses=new Set();
  for (const t of s.templates) { M.validateTemplate(t); fail(!ids.has(t.id),'Duplicate template ID.');ids.add(t.id); }
  for (const d of s.devices) {
    fail(Number.isInteger(d.address)&&d.address>=1&&d.address<=247&&!addresses.has(d.address)&&ids.has(d.templateId),'Invalid stored device.');
    fail(M.BAUDRATES.includes(d.baudrate)&&['N','E','O'].includes(d.parity)&&[1,2].includes(d.stopBits),'Invalid UART settings.');
    for (const [key,min,max] of [['pollMs',20,3600000],['timeoutMs',10,60000],['pauseMs',0,60000],['retries',0,10]])
      fail(Number.isInteger(d[key])&&d[key]>=min&&d[key]<=max,'Invalid stored timing.');
    addresses.add(d.address);d.writeEnabled=false;
  }
  return s;
}
function store(s) { s.revision++;sessionStorage.setItem(storageKey,JSON.stringify(s)); }
function template(s,id) { const t=s.templates.find(t=>t.id===id);fail(t,'Template not found.');return t; }
function device(s,id) { const d=s.devices.find(d=>d.address===Number(id));fail(d,'Device not found.');return d; }
function templateOptions(s) {return Object.fromEntries(s.templates.map(t=>[t.id,escape(t.name)]));}
function pageSchema(id,s) {
  let data=[{type:'form',submit:false,data:[display('simulation','Mode')]}], types={};
  const tm=templateOptions(s);
  if (id===root) {
    data.push(form('Device management',[link('create_device','New device')]),
      table('devices','Configured devices',[display('address','Address'),display('name','Name'),display('template','Template'),display('baudrate','Baud'),display('write','Write'),link('href','Settings','action')]));
  } else if (id===root+'_scan') {
    types.scan_device=[{type:'parent',title:'Address',code:'address'},{...input('name','Name'),code:'candidate_name'},
      {...select('templateId','Template',tm),code:'candidate_template'}];
    types.scan_parameter=[{type:'parent',title:'Offset',code:'register'},
      {...input('id','Parameter ID'),code:'candidate_id'},{...input('name','Name'),code:'candidate_name'}];
    data.push(scanForm('Device scan',[number('first','First address',1,247),number('last','Last address',1,247),...uartFields('scan_'),button('Scan devices','scan_devices'),display('summary','Result')],undefined,compact('Search addresses',['first','last','scan_baudrate','scan_parity','scan_stopBits'])),
      scanTable('found','Responding devices',[display('address','Address'),display('name','Name'),display('baudrate','Baud'),display('status','Status'),link('href','Registers','action'),link('add','Settings','add_text')],'scan_device'),
      scanForm('Add devices',[{type:'multiinput',title:'Devices to add',name:'scan_device',subtype:'scan_device',maxLine:maxDevices+1},button('Save devices','add_devices')],['scan_parameter']),
      scanForm('Register scan',[number('address','Device address',1,247),...uartFields('reg_'),select('fc','Function',{1:'01 · Coils',2:'02 · Discrete inputs',3:'03 · Holding registers',4:'04 · Input registers'}),input('regFirst','First offset (DEC or 0xHEX)'),input('regLast','Last offset (DEC or 0xHEX)'),button('Scan registers','scan_registers'),display('regSummary','Result')],undefined,compact('Search registers',['address','reg_baudrate','reg_parity','reg_stopBits','fc','regFirst','regLast'])),
      scanTable('registers','Responding registers',[display('register','Offset'),display('hex','Hex'),display('raw','Raw value'),display('status','Status')],'scan_parameter'),
      scanForm('Add discovered parameters',[select('templateId','Template',tm),{type:'multiinput',title:'Parameters to add',name:'scan_parameter',subtype:'scan_parameter',maxLine:M.LIMITS.parameters+1},button('Save parameters','add_parameter')],['scan_device']));
  } else if (id===root+'_templates') {
    data.push(table('templates','Templates',[display('id','ID'),display('name','Name'),display('parameters','Parameters'),display('devices','Devices'),link('href','Edit','action')]),
      form('Template library',[input('newId','New ID'),input('newName','Name'),button('Create template','create_template'),select('sourceId','Existing template',tm),button('Copy template','copy_template'),button('Delete unused template','delete_template','red')],
        [{title:'Create or copy',fields:['newId','newName','sourceId'] }]),
      form('Import JSON',[{...input('templateJson','Template JSON'),isJson:true},button('Import template','import_template')]));
  } else if (id===root+'_template') {
    types.parameter=parameterFields();
    data.push(form('Template definition',[display('templateId','Template ID'),input('name','Name'),...uartFields(),
      {type:'multiinput',name:'param',title:'Parameters',subtype:'parameter',class_name:'vertical',minLine:1,maxLine:M.LIMITS.parameters},
      button('Save template','save_template'),button('Clear all parameters','clear_parameters','red')]),
      {...form('Export JSON',[{...input('templateJson','Template JSON (copy to file)'),isJson:true}]),draft:false});
  } else if (id===root+'_device') {
    data.push(form('Device configuration',[number('address','RS-485 address',1,247),input('name','Name'),select('templateId','Template',tm),...uartFields(),
      number('pollMs','Polling interval (ms)',20,3600000),number('timeoutMs','Response timeout (ms)',10,60000),number('pauseMs','Inter-request pause (ms)',0,60000),number('retries','Retries',0,10),
      select('writeEnabled','Allow simulated writes',{0:'Disabled',1:'Enabled until reload'}),button('Save device','save_device'),button('Delete device','delete_device','red')],
      [{title:'Timing and retries',fields:['pollMs','timeoutMs','pauseMs','retries'],collapsed:true}]),
      table('readings','Parameters',[display('id','ID'),display('name','Name'),display('access','Access'),display('value','Value'),display('unit','Unit'),display('status','Status')]),
      {...form('Manual request (simulated)',[input('parameterId','Parameter ID'),input('value','Write value',{step:'any'}),
        select('confirmWrite','Confirm write',{0:'No',1:'Yes — simulated'}),button('Read all','read_all'),button('Read parameter','read_parameter'),button('Write parameter','write_parameter'),display('operation','Last operation')]),draft:false});
  }
  return {type:'group',title:'Custom Modbus RTU'+({[root]:'',[root+'_scan']:' · Scanner',[root+'_templates']:' · Templates',[root+'_template']:' · Template',[root+'_device']:' · Device'}[id]||''),url:'/'+id,'sub-menu':navPath,types,data};
}

function navValues(s) { return {ports_revision:s.revision,simulation:'Isolated simulation — no physical bus (16 registry slots shared on real MY_485)'}; }
function newDevice(s,address) {
  const sample=M.SAMPLE_DEVICES.find(d=>d.address===address), t=s.templates.find(t=>t.id===({1:'demo-meter',2:'demo-relay',5:'demo-sensor'})[address])||s.templates[0];
  fail(t,'Create a template first.');
  return {address,name:sample?.name||'New device',templateId:t.id,baudrate:sample?.baudrate||t.baudrate,parity:sample?.parity||parity(t.parity),stopBits:sample?.stopBits||t.stopBits,
    pollMs:1000,timeoutMs:200,pauseMs:20,retries:1,writeEnabled:false};
}
function scanValues(s,q) {
  const x=scan,context=q.get('id');
  // При выборе другого узла старые регистры нельзя использовать для карты нового узла.
  if(context!==x.context&&context!==null) {
    const address=integer(context,1,247,'device address'), found=x.results.find(r=>r.address===address);
    if(address!==x.address||found&&(found.baudrate!==x.register.baudrate||found.parity!==x.register.parity||found.stopBits!==x.register.stopBits)) {
      x.address=address;if(found)x.register={baudrate:found.baudrate,parity:found.parity,stopBits:found.stopBits};
      x.registers=[];x.regSummary='Not scanned';
    }
  }
  x.context=context;const address=x.address,reg=x.register;
  return {first:x.first,last:x.last,scan_baudrate:x.device.baudrate,scan_parity:x.device.parity,scan_stopBits:x.device.stopBits,summary:x.summary,
    address,reg_baudrate:reg.baudrate,reg_parity:reg.parity,reg_stopBits:reg.stopBits,fc:x.fc,regFirst:x.regFirst,regLast:x.regLast,regSummary:x.regSummary,
    templateId:s.templates[0]?.id||'',scan_device:[],scan_device_name:[],scan_device_templateId:[],scan_parameter:[],scan_parameter_id:[],scan_parameter_name:[]};
}
function scanTableValues(s,name) {
  if(name==='found') return {found:scan.results.map(r=>({address:String(r.address),name:escape(r.name||'—'),baudrate:r.baudrate,status:r.status,
    href:hash(root+'_scan',r.address),action:'Registers',add:hash(root+'_device',r.address,s.devices.some(d=>d.address===r.address)?{}:{new:'1'}),
    configured:s.devices.some(d=>d.address===r.address),add_text:s.devices.some(d=>d.address===r.address)?'Open':'Configure',candidate_name:r.name||'New device',candidate_template:s.templates.find(t=>t.id===({1:'demo-meter',2:'demo-relay',5:'demo-sensor'})[r.address])?.id||s.templates[0]?.id||''}))};
  return {registers:scan.registers.map(r=>({...r,register:String(r.register),hex:'0x'+r.register.toString(16).toUpperCase().padStart(4,'0'),raw:String(r.raw),
    candidate_id:'fc'+scan.fc+'_reg'+r.register,candidate_name:'Register '+r.register}))};
}
function scanRows(p,columns,limit) {
  const values=columns.map(key=>{const scalar=p.getAll(key),array=p.getAll(key+'[]');fail(!scalar.length||!array.length,'Mixed columns.');return array.length?array:scalar;});
  fail(values.every(col=>col.length===values[0].length)&&values[0].length<=limit+1,'Invalid selection.');
  const rows=[];
  for(let i=0;i<values[0].length;i++) {
    if(values[0][i]===''&&values[1][i]==='')continue;
    rows.push(values.map(col=>col[i]));
  }
  fail(rows.length>0&&rows.length<=limit,'Select rows within the limit.');return rows;
}
function pageValues(id,s,q) {
  const values=navValues(s);
  if(id===root) Object.assign(values,{create_device:hash(root+'_device','new'),create_device_text:'Add device',devices:s.devices.map(d=>({address:d.address,name:escape(d.name),template:escape(template(s,d.templateId).name),baudrate:d.baudrate,write:armed.has(d.address)?'Enabled':'Disabled',
    href:hash(root+'_device',d.address),action:'Open'}))});
  else if(id===root+'_scan') Object.assign(values,scanValues(s,q));
  else if(id===root+'_templates') Object.assign(values,{newId:'',newName:'',sourceId:s.templates[0]?.id||'',templateJson:'',templates:s.templates.map(t=>({id:t.id,name:escape(t.name),parameters:String(t.parameters.length),devices:String(s.devices.filter(d=>d.templateId===t.id).length),href:hash(root+'_template',t.id),action:'Edit'}))});
  else if(id===root+'_template') {
    const t=template(s,q.get('id'));
    Object.assign(values,{templateId:t.id,name:t.name,baudrate:t.baudrate,parity:parity(t.parity),stopBits:t.stopBits,templateJson:M.exportTemplate(t),param:t.parameters.map(p=>p.id)});
    for (const key of ['name',...Object.keys(parameterDefaults)]) values['param_'+key]=t.parameters.map(p=>p[key]??parameterDefaults[key]);
  } else if(id===root+'_device') {
    let address=q.get('id'), d;
    if(address==='new') {address=1;while(s.devices.some(d=>d.address===address))address++;d=newDevice(s,address);}
    else if(q.get('new')==='1') d=newDevice(s,integer(address,1,247,'address'));
    else d=device(s,address);
    const t=template(s,d.templateId), found=readings.get(d.address)||{values:new Map()};
    Object.assign(values,d,{writeEnabled:armed.has(d.address)?1:0,parameterId:'',value:'',confirmWrite:0,operation:escape(found.operation||'No requests'),readings:t.parameters.map(p=>({id:p.id,name:escape(p.name),access:p.access,value:found.values.get(p.id)?.value===null?'—':String(found.values.get(p.id)?.value??'—'),unit:escape(p.unit),status:escape(found.values.get(p.id)?.status||'not read')}))});
  }
  return values;
}
function unique(s,id) {fail(!s.templates.some(t=>t.id===id),'Template ID already exists.');fail(s.templates.length<M.LIMITS.templates,'Maximum number of templates.');}
function clone(t) {return JSON.parse(JSON.stringify(t));}
function disarmTemplate(s,id) {for(const d of s.devices)if(d.templateId===id){armed.delete(d.address);readings.delete(d.address);}}
function saveRows(p,previous) {
  const columns=['param','param_name',...Object.keys(parameterDefaults).map(k=>'param_'+k)];
  const entries=columns.map(key=>{
    const array=p.getAll(key+'[]'),scalar=p.getAll(key);
    fail(!array.length||!scalar.length,'Mixed parameter column formats.');
    return array.length?array:scalar;
  });
  // Отсутствующая таблица не означает удаление.
  if(entries.every(a=>!a.length))return previous;
  const count=entries[0].length;
  fail(count>0&&count<=M.LIMITS.parameters&&entries.every(a=>a.length===count),'Invalid parameter table.');
  const params=[],prior=new Map(previous.map(p=>[p.id,p]));
  for(let i=0;i<count;i++) {
    if(!entries[0][i]&&!entries[1][i]) {
      fail(['param_unit','param_readReg','param_writeReg','param_scale','param_offset','param_min','param_max'].every(key=>!entries[columns.indexOf(key)][i]),'Enter a parameter ID and name.');
      continue;
    }
    const row=Object.fromEntries(columns.map((key,j)=>[key==='param'?'id':key.slice(6),entries[j][i]]));
    const out={id:identifier(row.id),name:label(row.name,'parameter name'),unit:row.unit||'',access:row.access};
    for(const key of ['readFc','readReg','writeFc','writeReg'])out[key]=integer(row[key]||parameterDefaults[key],0,65535,key);
    for(const key of ['type','order'])out[key]=row[key]||parameterDefaults[key];
    for(const key of ['scale','offset','min','max'])out[key]=finite(row[key]===''?parameterDefaults[key]:row[key],key);
    params.push({...prior.get(out.id),...out});
  }
  return params;
}
function scanResult(rows) {const responded=rows.filter(r=>r.status==='response').length,exceptions=rows.filter(r=>r.status==='exception').length;return `${responded} responses, ${exceptions} exceptions, ${rows.length-responded-exceptions} timeouts`;}
function post(id,s,q,p) {
  fail(p.getAll('ports_revision').length===1&&p.get('ports_revision')===String(s.revision),'Settings changed. Reload the page.');
  for(const key of new Set(p.keys())) if(!key.endsWith('[]'))fail(p.getAll(key).length===1,'Duplicate field.');
  const command=p.get('command'), ok=msg=>({msg,refresh:true,ports_revision:s.revision});
  if(id===root+'_scan') {
    if(command==='scan_devices') {
      const first=integer(p.get('first'),1,247,'first address'),last=integer(p.get('last'),first,247,'last address'),settings=uart(p,'scan_');
      const rows=M.scanDevices({start:first,end:last,...settings});
      Object.assign(scan,{first,last,device:settings,results:rows.filter(r=>r.status!=='timeout'),summary:scanResult(rows)});return ok('Device scan complete.');
    }
    if(command==='scan_registers') {
      const address=integer(p.get('address'),1,247,'address'),fc=integer(p.get('fc'),1,4,'function'),start=integer(p.get('regFirst'),0,65535,'first offset'),end=integer(p.get('regLast'),start,65535,'last offset'),settings=uart(p,'reg_');
      const rows=M.scanRegisters({address,start,end,fc,...settings});
      Object.assign(scan,{address,fc,regFirst:start,regLast:end,register:settings,registers:rows.filter(r=>r.status==='response'),regSummary:scanResult(rows),context:q.get('id')});return ok('Register scan complete.');
    }
    if(command==='add_devices') {
      const rows=scanRows(p,['scan_device','scan_device_name','scan_device_templateId'],maxDevices);
      fail(s.devices.length+rows.length<=maxDevices,'Maximum device count.');
      const used=new Set(s.devices.map(d=>d.address));
      for(const [raw,name,templateId] of rows) {
        const address=integer(raw,1,247,'address'),found=scan.results.find(r=>r.address===address);
        fail(found&&!used.has(address),'Scan a new address first. Duplicate address is not allowed.');used.add(address);
        const d=newDevice(s,address);Object.assign(d,{name:label(name,'device name'),templateId:template(s,templateId).id,baudrate:found.baudrate,parity:found.parity,stopBits:found.stopBits});s.devices.push(d);
      }
      store(s);return ok('Devices saved.');
    }
    if(command==='add_parameter') {
      const rows=scanRows(p,['scan_parameter','scan_parameter_id','scan_parameter_name'],M.LIMITS.parameters);
      const t=template(s,p.get('templateId'));
      for(const [raw,id,name] of rows) {
        const offset=integer(raw,0,65535,'offset');fail(scan.context===q.get('id')&&scan.registers.some(r=>r.register===offset),'Scan this register first.');
        t.parameters.push({...parameterDefaults,id:identifier(id),name:label(name,'parameter name'),readFc:scan.fc,readReg:offset,type:scan.fc<3?'BOOL':'U16',max:scan.fc<3?1:65535});
      }
      M.validateTemplate(t);store(s);disarmTemplate(s,t.id);return ok('Parameters saved.');
    }
  } else if(id===root+'_templates') {
    if(command==='create_template'||command==='copy_template') {
      const newId=identifier(p.get('newId'));unique(s,newId);
      const copy=command==='copy_template'?clone(template(s,p.get('sourceId'))):{version:1,baudrate:9600,parity:'N',stopBits:1,parameters:[]};
      Object.assign(copy,{id:newId,name:label(p.get('newName'),'template name')});M.validateTemplate(copy);s.templates.push(copy);store(s);return ok('Template saved.');
    }
    if(command==='import_template') {
      const t=M.importTemplate(p.get('templateJson'));unique(s,t.id);t.parity=parity(t.parity);s.templates.push(t);store(s);return ok('Template imported.');
    }
    if(command==='delete_template') {
      const t=template(s,p.get('sourceId'));fail(!s.devices.some(d=>d.templateId===t.id),'Template is in use.');s.templates=s.templates.filter(v=>v.id!==t.id);store(s);return ok('Template deleted.');
    }
  } else if(id===root+'_template'&&['save_template','clear_parameters'].includes(command)) {
    const t=template(s,q.get('id'));
    const next=command==='clear_parameters'?{...t,parameters:[]}:{...t,name:label(p.get('name'),'template name'),...uart(p),parameters:saveRows(p,t.parameters)};
    M.validateTemplate(next);s.templates[s.templates.indexOf(t)]=next;store(s);disarmTemplate(s,t.id);
    return ok(command==='clear_parameters'?'Parameters cleared.':'Template saved.');
  } else if(id===root+'_device') {
    const newMode=q.get('id')==='new'||q.get('new')==='1';
    const current=newMode?null:device(s,q.get('id'));
    if(command==='save_device') {
      const address=integer(p.get('address'),1,247,'address'),templateId=template(s,p.get('templateId')).id;
      fail(!s.devices.some(d=>d.address===address&&d!==current),'Duplicate address.');
      fail(current||s.devices.length<maxDevices,'Maximum device count.');
      const enabled=variants(p.get('writeEnabled'),['0','1'],'write permission')==='1';
      const next={address,name:label(p.get('name'),'device name'),templateId,...uart(p),pollMs:integer(p.get('pollMs'),20,3600000,'poll interval'),timeoutMs:integer(p.get('timeoutMs'),10,60000,'timeout'),pauseMs:integer(p.get('pauseMs'),0,60000,'pause'),retries:integer(p.get('retries'),0,10,'retries'),writeEnabled:false};
      if(current)s.devices[s.devices.indexOf(current)]=next;else s.devices.push(next);
      store(s);
      if(current){armed.delete(current.address);readings.delete(current.address);}
      if(enabled)armed.add(address);else armed.delete(address);
      return {...ok('Device saved. Open its settings from the registry.'),refresh:!newMode&&address===Number(q.get('id'))};
    }
    fail(current,'Save the device before sending requests.');
    if(command==='delete_device') {s.devices=s.devices.filter(d=>d!==current);store(s);armed.delete(current.address);readings.delete(current.address);return {...ok('Device removed. Return to overview.'),refresh:false};}
    if(['read_all','read_parameter','write_parameter'].includes(command)) {
      const t=template(s,current.templateId), result=readings.get(current.address)||{values:new Map()};
      const selected=command==='read_all'?t.parameters.filter(p=>p.access==='R'||p.access==='RW'):t.parameters.filter(v=>v.id===p.get('parameterId'));
      fail(command==='read_all'||selected.length===1,'Select a valid parameter ID.');
      if(command==='write_parameter') {
        fail(p.get('confirmWrite')==='1'&&armed.has(current.address),'Enable and confirm simulated write.');
        const param=selected[0], response=M.writeParameter({...current,writeEnabled:true},param,finite(p.get('value'),'value'));
        result.values.set(param.id,response);
        if(response.status==='response'&&param.access==='RW')result.values.set(param.id,M.readParameter(current,param));
        result.operation='Write: '+response.status+(response.status==='response'&&param.access==='RW'?'; readback: '+result.values.get(param.id).status:'');
      } else {for(const param of selected)result.values.set(param.id,M.readParameter(current,param));result.operation='Read: '+selected.length+' parameter(s)';}
      readings.set(current.address,result);return ok(result.operation);
    }
  }
  throw Error('Unsupported command.');
}

export function modbusSettings(path,body,search='') {
  if(path===navPath)return body?{err:'Read-only menu.'}:submenu;
  const result=/^\/my_485_custom_results_(found|registers)$/.exec(path);
  if(result) {
    try { return body?{err:'Read-only scan results.'}:scanTableValues(state(),result[1]); }
    catch(error) { return {err:escape(error.message)}; }
  }
  const schema=/^\/pages\/([\w]+)\.json$/.exec(path),id=schema?.[1]||path.slice(1);
  if(!pages.includes(id))return null;
  try {
    const s=state();
    if(schema)return body?{err:'Read-only schema.'}:pageSchema(id,s);
    const q=new URLSearchParams(search);
    return body?post(id,s,q,new URLSearchParams(body)):pageValues(id,s,q);
  } catch(error) {return {err:escape(error.message)};}
}
export function resetModbus() {
  sessionStorage.removeItem(storageKey);armed.clear();readings.clear();
  scan={first:1,last:16,device:{baudrate:9600,parity:'N',stopBits:1},results:[],summary:'Not scanned',address:1,regFirst:0,regLast:15,fc:3,register:{baudrate:9600,parity:'N',stopBits:1},registers:[],regSummary:'Not scanned'};
}
