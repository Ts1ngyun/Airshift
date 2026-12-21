// Local-only desktop player. The sandboxed game runs in its own Chromium
// window, without an installed browser's mouse gestures or extensions.
const {app, BrowserWindow, Menu, dialog, screen} = require('electron')
const path = require('node:path')
const game = path.join(__dirname, 'Airshift.html')
let main
app.setName('Airshift')
if (process.platform === 'win32') app.setAppUserModelId('Airshift.Desktop')
function start() {
  Menu.setApplicationMenu(null)
  const {width, height} = screen.getPrimaryDisplay().workAreaSize
  main = new BrowserWindow({
    title: '掠空 AIRSHIFT', show: false, backgroundColor: '#081b24',
    width: Math.min(1536, width), height: Math.min(958, height),
    minWidth: 720, minHeight: 450, autoHideMenuBar: true,
    icon: path.join(__dirname, 'mark.png'),
    webPreferences: {
      sandbox: true, contextIsolation: true, nodeIntegration: false, webSecurity: true,
      webviewTag: false, navigateOnDragDrop: false, spellcheck: false,
      partition: 'persist:airshift'
    }
  })
  const page = main.webContents
  // Mouse 4/5 are pitch controls in the game. Do not navigate on a chord.
  main.on('app-command',(event,cmd)=>{
    if(cmd==='browser-backward'||cmd==='browser-forward')event.preventDefault()
  })
  page.setWindowOpenHandler(() => ({action: 'deny'}))
  page.on('will-navigate', event => event.preventDefault())
  page.on('context-menu', event => event.preventDefault())
  page.on('before-input-event', (event, input) => {
    if (input.key === 'F11' && input.type === 'keyDown' && !input.isAutoRepeat) {
      event.preventDefault()
      main.setFullScreen(!main.isFullScreen())
    }
  })
  const allowed = (contents, permission) =>
    contents === page && (permission === 'pointerLock' || permission === 'fullscreen')
  page.session.setPermissionCheckHandler(allowed)
  page.session.setPermissionRequestHandler((contents, permission, done) => done(allowed(contents, permission)))
  page.session.webRequest.onBeforeRequest({urls: ['http://*/*', 'https://*/*', 'ws://*/*', 'wss://*/*']},
    (_, done) => done({cancel: true}))
  main.once('ready-to-show', () => main.show())
  main.on('closed', () => { main = null })
  main.loadFile(game).catch(error => {
    // Closing or refreshing a still-loading window cancels the first navigation.
    if (!main || main.isDestroyed() || error.code === 'ERR_ABORTED' || error.errno === -3) return
    console.error('Airshift startup failed', error)
    dialog.showErrorBox('掠空 AIRSHIFT', process.platform === 'darwin' ? '游戏文件加载失败。请重新解压完整的 Airshift.app。' : '游戏文件加载失败。请将整个压缩包解压到普通文件夹，保留所有文件，再打开 Airshift.exe。')
    app.quit()
  })
}
if (!app.requestSingleInstanceLock()) app.quit()
else {
  app.on('second-instance', () => {
    if (!main) return
    if (main.isMinimized()) main.restore()
    main.focus()
  })
  app.whenReady().then(start)
  app.on('window-all-closed', () => app.quit())
}
