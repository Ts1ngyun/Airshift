// Delay all flight, input and audio setup until the notice has been acknowledged.
import notice from '../DISCLAIMER.md'
import license from '../LICENSE'
import sources from '../NOTICE.md'

const $ = id => document.getElementById(id)
const dialog = $('pilotNotice')
const check = $('readNotice')
const enter = $('enterLobby')
const body = $('noticeBody')
const key = 'airshift.notice'
const text = notice.trim().replaceAll('\r\n','\n')
const [heading, ...sections] = text.split(/^## /m)
$('noticeAuthor').textContent = heading.split('\n')[2]
for (const block of sections) {
  const [title, ...lines] = block.trim().split('\n')
  const row = document.createElement('section')
  const h = document.createElement('h3')
  const p = document.createElement('p')
  h.textContent = title
  p.textContent = lines.join('\n').trim()
  row.append(h,p)
  $('noticeSections').append(row)
}
$('noticeMIT').textContent = license.trim()
// Keep the credits legible in the offline player without creating external links.
$('noticeSources').textContent = sources.trim()
  .replace(/^#+ /gm, '')
  .replace(/\[([^\]]+)\]\(([^)]+)\)/g, '$1 ($2)')
  .replaceAll('`', '')
  .replace(/^\|[-|]+\|\r?\n/gm, '')
  .replace(/^\| (.+?) \| (.+?) \| (.+?) \|$/gm, '$1 · $2 · $3')

// Exact text comparison also prompts again if the actual terms change.
let accepted = false
try { accepted = localStorage.getItem(key) === text } catch {}
// On short screens keep the acknowledgement unavailable until the final
// required paragraph is in view. The two expandable references are optional.
function checkReading() {
  if (accepted || check.checked || !dialog.open) return
  const last = $('noticeSections').getBoundingClientRect().bottom
  check.disabled = last > body.getBoundingClientRect().bottom + 1
  $('readLabel').textContent = check.disabled ? '请向下滚动，读完须知' : '我已阅读并知悉以上内容'
}
body.addEventListener('scroll', checkReading)
new ResizeObserver(checkReading).observe(body)
function showNotice() {
  body.querySelectorAll('details').forEach(d => d.open = false)
  check.checked = false
  check.parentElement.hidden = accepted
  enter.textContent = accepted ? '返回大厅' : '进入大厅'
  enter.disabled = !accepted
  dialog.showModal()
  body.scrollTop = 0
  checkReading()
}
function boot() {
  $('lobby').inert = false
  import('./main.js')
}
dialog.addEventListener('cancel', event => {
  if (!accepted) event.preventDefault()
})
// Do not let game shortcuts open other panels while reviewing the terms.
dialog.addEventListener('keydown', event => event.stopPropagation())
check.addEventListener('change', () => { enter.disabled = !check.checked })
enter.addEventListener('click', () => {
  if (accepted) return dialog.close()
  if (!check.checked) return
  accepted = true
  try { localStorage.setItem(key, text) } catch {}
  dialog.close()
  boot()
})
$('reviewNotice').addEventListener('click', showNotice)
if (accepted) boot()
else showNotice()
