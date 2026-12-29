'use strict';
(() => {
  const report = window.HUSH_RESULTS;
  const $ = id => document.getElementById(id);
  const num = v => Number(v);
  const pc = (v, d=0) => (100*num(v)).toFixed(d)+'%';
  const movie=$('movie'), still=$('still'), mixer=$('mix'), toggle=$('toggle');
  function element(type, txt, cls) {
    const e = document.createElement(type);
    if(txt!==undefined) e.textContent=txt;
    if(cls) e.className=cls;
    return e;
  }
  const lab = {
    movie:[
      ['0:00  投掷诱饵',0],['0:03  门内与门外',3.5],['0:06  连廊绕行',6.65],
      ['0:08  全部密封',8.4],['0:10  直线对照',9.95],['0:12  露出头肩',11.9],
      ['0:14  蹲下',14.3],['0:16  关闭灯光',16.45]
    ],
    door:[
      ['直通','door_open','从 07 号门传来','守卫在另一间货舱。门打开时，绿色折线通过中间的门洞。调查点落在守卫一侧的门前。','07 号门内侧','2 进入听觉实验，E 开关 07 号门。'],
      ['绕行','door_detour','守卫改查连廊东口','最近的门关闭后，经过北侧两扇门的总损耗更小。守卫得到的是连廊东口的线索，无法直接获知声源坐标。','连廊东口','按 2 后再按 E。等门完全关闭，下一次声音会从连廊传来。'],
      ['漏声','door_leak','听到门缝里的低频','关闭旁路，换成能漏声的门。声音仍能透过门板，但低通截止频率降到 530 Hz。','07 号门内侧','按 2 后再按 V。按空格可手动发声。'],
      ['密封','door_sealed','没有路径，也没有线索','把 07 号门完全密封并断开两条旁路。即使声源很响，也不会给守卫派发新的调查事件。','未触发','按 2 后再按 X。等门关闭后按空格重复测试。'],
      ['直线对照','door_baseline','忽略墙体会怎样','保留刚才的密封条件，只按两点直线距离筛选。守卫隔墙听到声音，还拿到了声源本身的位置。','声源本身','按 2、X，等门关闭再按 B。对照由本项目实现。']
    ],
    cover:[
      ['露出头肩','cover_lit','箱子挡住了身体中心','头和双肩三条视线仍然畅通。照明足够时，持续露出约 2.9 秒就会被发现。','3 进入视觉实验。黄线可见，红线停在箱体处。'],
      ['蹲下','cover_low','五个部位都被挡住','蹲下改变采样点的高度。没有任何部位可见，于是这次扫描连受光射线都不需要发出。','按 3 后再按 C，观察警觉条在宽限期后回落。'],
      ['关灯','cover_dark','露出相同，亮度不同','头肩仍能被看见，工作灯熄灭后证据低于本关 11.5% 的阈值。守卫不会继续积累新的警觉。','按 3 后再按 F。蓝线代表可见但昏暗的部位。'],
      ['走出掩体','cover_clear','从箱子旁探出全身','目标移动到箱子旁边，五条视线都能到达。证据比只露出头肩时更强。','按 3 后用 S 横向移动，Q 可切换俯视视角。'],
      ['单点对照','cover_baseline','只看中心会漏掉头肩','单条视线在箱子前终止。后台仍显示多点诊断值，但守卫只使用单点判定，警觉保持为零。','按 3 后再按 B。对照由本项目实现。']
    ]
  };
  let mode='movie';
  const names={movie:'FREIGHT TERMINAL　 /　 07',door:'PORT ECHO　 /　 02',cover:'SHADE WATCH　 /　 03'};
  const buttons = Array.from(document.querySelectorAll('[data-mode]'));
  function describe(entries) {
    $('numbers').replaceChildren();
    for(const [k,v] of entries){
      const group=element('div');
      group.append(element('dt',k),element('dd',v));
      $('numbers').append(group);
    }
  }
  function highlight(which) {
    for(const [i,b] of Array.from($('picks').children).entries())
      b.setAttribute('aria-pressed',String(i===which));
  }
  function wipe(){
    const enabled=toggle.checked && mode!=='movie';
    $('reference').hidden=$('split').hidden=$('wipe').hidden=!enabled;
    $('stack').style.setProperty('--divider',$('divider').value+'%');
  }
  $('divider').addEventListener('input',wipe);
  toggle.addEventListener('change',wipe);
  function display(i) {
    highlight(i);
    const item=lab[mode][i], name=item[1], data=report.frames[name];
    const [shortLabel, , heading, text]=item;
    const isDoor=mode==='door';
    $('title').textContent=heading;
    $('explain').textContent=text;
    $('hint').textContent=item.at(-1);
    const base=lab[mode][i===0?1:0];
    $('frame').src='Frames/'+name+'.png';
    $('frame').alt=heading+'。'+text;
    $('original').href='Frames/'+name+'.png';
    $('original').textContent='打开原图 ↗';
    $('reference').src='Frames/'+base[1]+'.png';
    $('from').textContent=base[0];
    $('to').textContent=shortLabel;
    $('compare').querySelector('span').textContent='与「'+base[0]+'」左右对照';
    $('foot').textContent='UE 关卡实拍　 /　 '+shortLabel+'　·　 1600 × 900';
    if(isDoor) {
      const heard=data.heard==='1';
      describe([['收到的声级',heard?(82-num(data.loss)).toFixed(1)+' dB':'无信号'],
        ['传输损耗',heard?num(data.loss).toFixed(1)+' dB':'断路'],['调查位置',item[4]]]);
    } else {
      describe([['可见部位权重',pc(data.visible)],
        ['可见部位亮度',pc(data.light,1)],['用于判定的证据',pc(data.active_evidence,1)]]);
    }
    wipe();
  }
  function setMode(next){
    mode=next;
    const isMovie=mode==='movie';
    if(!isMovie) movie.pause();
    movie.hidden=!isMovie;
    still.hidden=$('compare').hidden=isMovie;
    toggle.checked=false;
    $('divider').value='50';
    buttons.forEach(b=>b.setAttribute('aria-pressed',String(b.dataset.mode===mode)));
    $('product').textContent=names[mode];
    $('picks').replaceChildren();
    lab[mode].forEach(([label, value],i)=>{
      const b=element('button',label);
      b.addEventListener('click',()=>{
        if(!isMovie)display(i);
        else{movie.currentTime=value; highlight(i); movie.play().catch(()=>{});}
      });
      $('picks').append(b);
    });
    if(!isMovie){display(mode==='door'?1:0);return;}
    $('title').textContent='从西侧潜入';
    $('explain').textContent='取得东侧的数据匣，抵达东南角的撤离台。可以扔出诱饵让巡逻机离开，或从北侧连廊绕行。';
    $('original').href='HushDock.mp4';
    $('original').textContent='打开原片 ↗';
    $('foot').textContent='UE 实时场景录制　 /　 1080p　·　20 秒　·　无声';
    $('hint').textContent='点击时间点跳看。上方两个实验可切换真实关卡截图，拖动分界线比较结果。';
    describe([]);
    showCue();
  }
  function showCue(){
    if(mode==='movie') highlight(lab.movie.filter(item=>movie.currentTime>=item[1]).length-1);
  }
  movie.addEventListener('timeupdate',showCue);
  buttons.forEach(b=>b.addEventListener('click',()=>setMode(b.dataset.mode)));
  if(!report){
    $('hint').textContent='找不到本地测量文件，请完整解压资料目录。';
    return;
  }
  setMode(mode);
  const soundNames=['开门','门缝漏声','同室右侧','全部密封','连廊绕行'];
  const clips=[];
  report.audio.forEach((r,i)=>{
    const btn=element('button',undefined,'clip');
    const peak=Math.max(num(r.left_rms_dbfs),num(r.right_rms_dbfs));
    const bar=element('span',undefined,'hz'), track=element('b'), fill=element('i');
    fill.style.width=pc(r.high_band_fraction,2);
    track.append(fill);
    bar.append(track,element('em',r.peak?pc(r.high_band_fraction,1):'—'));
    btn.disabled=true;
    btn.append(element('span',soundNames[i]),element('span',r.peak?peak.toFixed(1)+' dBFS':'静音','rms'),bar);
    btn.addEventListener('click',()=>{
      mixer.currentTime=.82*i;
      mixer.play().catch(()=>{});
    });
    clips.push(btn);
    $('clips').append(btn);
  });
  mixer.volume=.38;
  const mixFile=$('mixFile');
  let localAudio;
  function enableAudio(ready,message) {
    mixer.hidden=!ready;
    $('mixStatus').textContent=message;
    clips.forEach((b,i)=>{
      b.disabled=!ready;
      b.children[0].textContent=(ready?'▷ ':'')+soundNames[i];
    });
  }
  mixFile.addEventListener('change',()=>{
    const file=mixFile.files[0];
    if(!file)return;
    mixer.pause();
    enableAudio(false,'正在读取本地文件…');
    if(localAudio)URL.revokeObjectURL(localAudio);
    localAudio=URL.createObjectURL(file);
    mixer.src=localAudio;
  });
  mixer.addEventListener('loadedmetadata',()=>{
    const valid=Math.abs(mixer.duration-4.1)<.001;
    enableAudio(valid,valid?'点击任一条件试听。':'请选择由复现脚本生成的 4.1 秒 WAV。');
  });
  mixer.addEventListener('error',()=>enableAudio(false,'无法打开录音，请选择本地生成的 WAV。'));
  function markAudio() {
    const i=Math.floor(mixer.currentTime/.82);
    clips.forEach((b,n)=>b.classList.toggle('on',!mixer.paused && n===i));
  }
  ['play','timeupdate','pause','ended','seeking'].forEach(e=>mixer.addEventListener(e,markAudio));
  $('profile').textContent=report.engine+'　 /　 '+report.profile;
  const total=report.checks+report.missions+report.controls;
  $('totals').textContent=total+' 项运行时检查和 '+report.editor+' 项编辑器测试通过。三房间拓扑的 '+report.reference.cases+' 组独立穷举对照中，差异超出容差的有 '+report.reference.mismatches+' 组。';
  for(const [key,label] of [
    ['echo_32_single','3 扇门 / 32 次单独查询'],['echo_32_batch','3 扇门 / 32 个听者批量查询'],
    ['echo_112g_32ears','112 扇门 / 32 个听者批量查询'],
    ['shade_64lamps_16_cold','64 盏灯 / 16 次独立扫描'],
    ['shade_64lamps_16_shared','64 盏灯 / 16 次共享受光扫描']]){
    const t=report.timings.find(a=>a.operation===key);
    if(!t)continue;
    const tr=element('tr');
    for(const text of [label,(num(t.p50_us)/1000).toFixed(4),(num(t.p95_us)/1000).toFixed(4)])
      tr.append(element('td',text));
    $('times').append(tr);
  }
})();
