// task SAR: the shell's computer-audio handler in a bare Electron (no app), with the app's permission rules: an unarmed getDisplayMedia is
// refused, an armed one gets a screen source plus loopback audio. Run: xvfb-run -a <electron 45> --no-sandbox tools/native-lab/sar/main.js  (prints RESULT {...})
const { app, BrowserWindow, ipcMain, session, desktopCapturer, systemPreferences, shell } = require('electron');
const SAR = require(require('path').join(__dirname, '..', '..', '..', 'desktop', 'sar-capture.js'));
SAR.flags(app);
app.whenReady().then(async () => {
  const AL=new Set(['media','display-capture','audioCapture','speaker-selection','midi','midiSysex','fileSystem','clipboard-read','clipboard-sanitized-write','fullscreen','window-management','persistent-storage','storage-access','unlimited-storage']);session.defaultSession.setPermissionRequestHandler((wc,p,cb)=>{cb(AL.has(p))});session.defaultSession.setPermissionCheckHandler((wc,p)=>{return AL.has(p)});SAR.setup({ ipcMain, app, session, desktopCapturer, systemPreferences, shell });
  const w = new BrowserWindow({ show: false, webPreferences: { preload: __dirname + '/pre.js' } });
  await w.loadFile(__dirname + '/p.html');
  const r = await w.webContents.executeJavaScript(`(async()=>{const o={};o.status=await sar.status();
    try{await navigator.mediaDevices.getDisplayMedia({video:true,audio:true});o.unarmed='granted?!'}catch(e){o.unarmed='refused: '+e.name}
    await sar.arm();
    try{const s=await navigator.mediaDevices.getDisplayMedia({video:true,audio:true});o.armed={v:s.getVideoTracks().length,a:s.getAudioTracks().length,as:s.getAudioTracks().map(t=>t.readyState)};s.getTracks().forEach(t=>t.stop())}catch(e){o.armed='error: '+e.name+' '+e.message}
    return JSON.stringify(o)})()`);
  console.log('RESULT', r); app.quit();
});
