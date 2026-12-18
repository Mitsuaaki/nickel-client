// Read-only compatibility check for a local copy of the supported Minecraft menu.
// Execute only the menu builder and two callbacks with a simulated account service.
import { readFileSync } from 'node:fs';
import { createHash } from 'node:crypto';
import { Script, runInNewContext } from 'node:vm';
import assert from 'node:assert/strict';

const stock = '73fa5e515e820a24ba9326e5acab0dacae91a30e017f36224a984a616ab26584';
const legacy = 'ea229e1370b5fec0eb482fd251e2d74174929eb8eedbd2af9d46a1c076872abf';
const hash = data => createHash('sha256').update(data).digest('hex');
const enabled = 'a6fa9d3e4680bfd17f3b656c4d436c970232322675c80885e1b99acb91a15179';
const component = readFileSync(new URL('../ui/profile-signout.js',import.meta.url),'utf8').replace(/\r\n?/g,'\n').trim();
const row = Buffer.from(',t.createElement('+component+',null)');
const insertAt = 1661964;
assert.equal(row.length,1970);
const source = readFileSync(process.argv[2]);
assert([stock, legacy, enabled].includes(hash(source)), 'Unexpected menu version');
const old = hash(source)===enabled ? Buffer.concat([source.subarray(0,insertAt),source.subarray(insertAt+row.length)]) : source;
const original = Buffer.from(old), prior = Buffer.from(old);
const offset = 2446122;
original.write('t===ei.UWP_GDK_PC||', offset);
prior.write('/* Nickel logout */', offset);
assert.equal(hash(prior),legacy);
const next = Buffer.concat([prior.subarray(0,insertAt),row,prior.subarray(insertAt)]);
if (hash(source)===enabled)assert.deepEqual(next,source);
assert.equal(hash(original), stock);
assert.equal(hash(next), enabled);
assert.deepEqual(prior.subarray(0, offset), original.subarray(0, offset));
assert.deepEqual(prior.subarray(offset + 19), original.subarray(offset + 19));
new Script(next.toString()); // parse the complete page bundle without evaluating the application

function between(js, begin, end, pos) {
  const first = js.indexOf(begin, pos);
  assert(first >= 0);
  const last = js.indexOf(end, first + begin.length);
  assert(last > first && last - first < 3000);
  return js.slice(first + begin.length, last);
}
function profileMenu(data) {
  const js = data.toString();
  const pos = js.lastIndexOf('om("PlayerOptionsModal")');
  assert(pos >= 0);
  const builder = between(js, 'p=T(', ',[l],[i,Md()', pos);
  const logout = between(js, 'P=J(', ',[],[s])', pos);
  const select = between(js, 'I=(0,t.useCallback)(', ',[e,E,b,h,v,y,S,w,k,P,C,f,g])', pos);
  const calls = { exits:0, closed:0 };
  const ctx = {
    jO: platform => platform !== 'mobile', l: text => text, aFe: Object.assign,
    KD:{ Self:'me', TwoWayFriend:'friend', Following:'following' },
    ei:{ UWP_GDK_PC:'windows', XBOX:'xbox' }, $D:{ FAVORITE:1 },
    lFe:new Proxy({}, {get:(_, key) => key}), gI:{ ExternalLink:1 },
    e:() => calls.closed++
  };
  const isolated = text => runInNewContext('('+text+')', ctx, {timeout: 200});
  const make = isolated(builder);
  ctx.P = isolated(logout)({ signOutOfMicrosoftAccount:() => calls.exits++ });
  return {calls, select:isolated(select),
    open:(platform, isInGame, relation, allowed, restricted) =>
      Array.from(make({relation}, platform, {userPermissions:{addFriends:{allowed}}}, {isInGame}, restricted))};
}
const before = profileMenu(original);
const after = profileMenu(next);
let cases=0;
for (const platform of ['windows','xbox','mobile','other'])
for (const world of [true,false])
for (const player of ['me','friend','following','other'])
for (const friends of [true,false])
for (const restricted of [true,false]) {
  const ids = list => list.map(item => item.testId);
  const a = ids(before.open(platform,world,player,friends,restricted));
  const b = ids(after.open(platform,world,player,friends,restricted));
  const target = platform === 'windows' && player === 'me' && !world;
  if (target) {
    assert(!a.includes('sign-out'));
    assert.equal(b.filter(id => id === 'sign-out').length,1);
    assert.deepEqual(b.filter(id => id !== 'sign-out'),a);
  } else assert.deepEqual(a,b);
  cases++;
}
assert.equal(after.calls.exits,0);
const button = after.open('windows',false,'me',true,false).find(x => x.testId === 'sign-out');
assert(button);
after.select(button.value);
assert.deepEqual(after.calls,{exits:1,closed:1});
// Evaluate the actual account row in isolation with reactive models and a fake native callback.
function settingsTest() {
  const full = next.toString();
  const code = between(full,'"account.gamertag":',',"account.account_information"',0);
  const model = {isLoggedInWithMicrosoftAccount:true};
  const session = {isInGame:false};
  const events=[];
  let now=10000, error=false, compact=false;
  const react = {
    createElement(type,props,...children) {
      if(typeof type==='function')return type({...props,children});
      return {type,props,children};
    },
    useRef:initial=>({current:initial}),
    useState:initial=>[initial, v=>{error=v;}]
  };
  const ctx = {
    t:react, Wo:x=>x, PR:model, cx:session, Wp:'row',kg:'original',Rg:'label',ap:'avatar',
    T:(callback,_,sources)=>callback(...sources),
    J:(callback,_,sources)=>(...args)=>callback(...sources)(...args),
    Q:v=>v, Dr:()=>true,tue:x=>x,Gue:()=>({name:'Tag',hidden:false}),
    eB:()=>({data:{xblName:'Player'}}),Yue:()=>compact,om:()=>({t:()=> 'Выход'}),
    oe:({when,condition=true,children})=>when===condition?children[0]:null,
    qK:'item',ime:'button',Date:{now:()=>now}
  };
  const render=runInNewContext('('+code+')',ctx,{timeout:200});
  const panel=()=>render({id:'account.gamertag'});
  const view=()=>{
    const result=panel();
    assert.equal(result.type,'row');
    assert.equal(result.children[0].type,'original');
    return result.children[1];
  };
  model.signOutOfMicrosoftAccount=()=>events.push('logout');
  const normal=view();
  assert.equal(normal.type,'item');
  const action=normal.props.buttons;
  assert.equal(action.type,'button');
  assert.equal(action.children[0],'Выход');
  assert.equal(action.props.disabled,false);
  assert.equal(normal.props.buttonPosition,'right');
  compact=true;
  assert.equal(view().props.buttonPosition,'bottom');
  assert.equal(events.length,0);
  session.isInGame=true;
  action.props.onClick();
  assert.equal(view(),null);
  session.isInGame=false;
  model.isLoggedInWithMicrosoftAccount=false;
  action.props.onClick();
  assert.equal(view(),null);
  assert.equal(events.length,0);
  model.isLoggedInWithMicrosoftAccount=true;
  action.props.onClick();action.props.onClick();
  assert.deepEqual(events,['logout']);
  now+=1200;
  model.signOutOfMicrosoftAccount=()=>{throw new Error('test refusal');};
  action.props.onClick();
  assert(error);
  delete model.signOutOfMicrosoftAccount;
  assert.equal(view().props.buttons.props.disabled,true);
  return 'direct account handler tested';
}
console.log(JSON.stringify({scenarios:cases, syntax:true, openingExits:0, mockClickExits:1,
  settings:settingsTest(), installed:hash(source)===enabled}));
