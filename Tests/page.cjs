// Exercise the offline controls with a small DOM test double. No browser, network or dependencies.
'use strict';
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');
const root = path.resolve(__dirname, '..', 'Docs');
const load = name => fs.readFileSync(path.join(root, name), 'utf8');

class Element {
  constructor(type) {
    this.type = type;
    this.children = [];
    this.dataset = {};
    this.attrs = {};
    this.handlers = {};
    this.paused = true;
    this.currentTime = 0;
    this.textContent = '';
    this.hidden = false;
    this.checked = false;
    this.style = {setProperty: (key, value) => {this.style[key] = value;}};
    this.classList = {toggle: (name, on) => {this.attrs[name] = !!on;}};
  }
  append(...items) {this.children.push(...items);}
  replaceChildren(...items) {this.children = items;}
  setAttribute(key, value) {this.attrs[key] = value;}
  querySelector(type) {return this.children.find(e => e.type === type);}
  addEventListener(name, fn) {(this.handlers[name] ??= []).push(fn);}
  fire(name) {for (const fn of this.handlers[name] || []) fn();}
  click() {this.fire('click');}
  play() {this.paused=false; this.fire('play'); return Promise.resolve();}
  pause() {this.paused=true; this.fire('pause');}
}

function mount(hasData=true) {
  const page = load('index.html');
  const elements = {};
  for (const [, type, id] of page.matchAll(/<(\w+)[^>]*?\sid="([^"]+)"/g)) {
    elements[id] = new Element(type);
  }
  elements.compare.append(new Element('span'));
  const modes = [...page.matchAll(/data-mode="(\w+)"/g)].map(([,mode]) => {
    const b = new Element('button');
    b.dataset.mode=mode;
    return b;
  });
  const document = {
    getElementById(id) {assert.ok(elements[id], id); return elements[id];},
    createElement(type) {return new Element(type);},
    querySelectorAll(selector) {assert.equal(selector, '[data-mode]'); return modes;}
  };
  const URL = {createObjectURL:file=>'blob:'+file.name, revokeObjectURL:()=>{}};
  const context = vm.createContext({document, window:{}, URL});
  if (hasData) vm.runInContext(load('Measured/results.js'), context);
  vm.runInContext(load('dock.js'), context);
  return {e:elements, modes, data:context.window.HUSH_RESULTS};
}

const {e, modes, data} = mount();
assert.equal(modes.length,3);
assert.equal(e.movie.hidden,false);
assert.equal(e.still.hidden,true);
assert.equal(e.picks.children.length,8);
assert.equal(e.times.children.length,5);
assert.match(e.totals.textContent, new RegExp((data.checks+data.missions+data.controls)+' 项'));
let last=-1;
for (const cue of e.picks.children) {
  cue.click();
  assert.equal(e.movie.paused,false);
  assert.ok(e.movie.currentTime>last && e.movie.currentTime<20);
  e.movie.fire('timeupdate');
  assert.equal(cue.attrs['aria-pressed'],'true');
  last=e.movie.currentTime;
}
const images = new Set();
for (const mode of modes.slice(1)) {
  mode.click();
  assert.equal(e.movie.paused,true);
  assert.equal(e.movie.hidden,true);
  assert.equal(e.still.hidden,false);
  assert.equal(e.compare.hidden,false);
  assert.equal(e.picks.children.length,5);
  for (const option of e.picks.children) {
    option.click();
    assert.equal(e.numbers.children.length,3);
    assert.equal(option.attrs['aria-pressed'],'true');
    assert.notEqual(e.frame.src,e.reference.src);
    assert.equal(e.original.href,e.frame.src);
    assert.ok(fs.existsSync(path.join(root,e.frame.src)));
    images.add(e.frame.src);
    for (const node of e.numbers.children) {
      assert.doesNotMatch(node.children[1].textContent,/undefined|NaN/);
    }
    e.toggle.checked=true;
    e.toggle.fire('change');
    assert.equal(e.reference.hidden,false);
    for (const value of ['0','43','100']) {
      e.divider.value=value;
      e.divider.fire('input');
      assert.equal(e.stack.style['--divider'],value+'%');
    }
    e.toggle.checked=false;
    e.toggle.fire('change');
    assert.equal(e.reference.hidden,true);
    if (e.frame.src.endsWith('door_sealed.png')) assert.equal(e.numbers.children[0].children[1].textContent,'无信号');
    if (e.frame.src.endsWith('cover_baseline.png')) assert.equal(e.numbers.children[2].children[1].textContent,'0.0%');
  }
}
assert.equal(images.size,10);
modes[0].click();
assert.equal(e.movie.hidden,false);
assert.equal(e.original.href,'HushDock.mp4');
assert.equal(e.mix.paused,true);
assert.ok(e.mix.volume<=.4);
assert.equal(e.clips.children.length,5);
assert.ok(e.clips.children.every(btn=>btn.disabled));
assert.equal(e.mix.src,undefined);
e.mixFile.files=[{name:'mixer-ab.wav'}];
e.mixFile.fire('change');
assert.equal(e.mix.src,'blob:mixer-ab.wav');
e.mix.duration=1;
e.mix.fire('loadedmetadata');
assert.equal(e.mix.hidden,true);
assert.ok(e.clips.children.every(btn=>btn.disabled));
e.mixFile.fire('change');
e.mix.duration=4.1;
e.mix.fire('loadedmetadata');
assert.equal(e.mix.hidden,false);
for (const [i,btn] of e.clips.children.entries()) {
  assert.equal(btn.disabled,false);
  btn.click();
  assert.ok(Math.abs(e.mix.currentTime-i*.82)<1e-8);
  e.mix.fire('timeupdate');
  assert.equal(btn.attrs.on,true);
  e.mix.pause();
  assert.equal(btn.attrs.on,false);
}
e.mix.fire('error');
assert.ok(e.clips.children.every(btn=>btn.disabled));
assert.match(mount(false).e.hint.textContent, /测量文件/);
console.log('PASS  offline logic: 8 movie cues, 10 distinct scenes, 30 wipe positions, 5 audio cues, 5 timings, missing data');
