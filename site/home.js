async function latest() {
  const response = await fetch('https://api.github.com/repos/y7ut/Orbit/releases/latest')
  if (!response.ok) return
  const {tag_name: tag, assets} = await response.json()
  if (!/^v\d+\.\d+\.\d+$/.test(tag)) return
  const zip = 'Orbit-beta' + tag.slice(1) + '.zip'
  if (!assets.some(asset => asset.name === zip && asset.state === 'uploaded')) return
  const download = document.querySelector('#download')
  // Never replace a verified download with a stale cached release.
  const baseline = download.dataset.version.split('.').map(Number)
  const candidate = tag.slice(1).split('.').map(Number)
  const diff = candidate.findIndex((n, i) => n !== baseline[i])
  if (diff >= 0 && candidate[diff] < baseline[diff]) return
  const notes = document.querySelector('#notes')
  download.href = notes.href + '/download/' + tag + '/' + zip
  download.querySelector('b').textContent = '下载 Orbit ' + tag
  notes.href += '/tag/' + tag
  notes.textContent = '版本说明与 SHA-256 ↗'
}
latest().catch(() => {}) // Offline or rate-limited: keep the verified download and release list.

const form = document.querySelector('#playlist-form')
const input = document.querySelector('#playlist-name')
const result = document.querySelector('#result')
const hint = result.textContent

input.addEventListener('input', () => {
  result.textContent = hint
  result.classList.remove('error')
  input.removeAttribute('aria-invalid')
})

form.addEventListener('submit', event => {
  event.preventDefault()
  const name = input.value.trim().replace(/(?:\.m3u8)+$/i, '').trim()
  const filename = name + '.m3u8'
  let error
  if (!name) error = '请输入歌单名称。'
  else if (/^[.]|[.]$|[<>:"/\\|?*\x00-\x1f\x7f]/.test(name)) {
    error = '请去掉首尾的点、路径分隔符或文件名特殊字符。'
  } else if (/^(con|prn|aux|nul|com[1-9]|lpt[1-9])(\.|$)/i.test(name)) {
    error = '这是系统保留名称，请换一个名字。'
  } else if (new TextEncoder().encode(filename).length > 255) {
    error = '名称过长，请缩短到 250 个 UTF-8 字节以内。'
  }
  if (error) {
    input.setAttribute('aria-invalid', 'true')
    result.classList.add('error')
    result.textContent = error
    input.focus()
    return
  }
  // Orbit accepts an empty file. Do not add a header, BOM or trailing line.
  const link = document.createElement('a')
  link.href = URL.createObjectURL(new Blob([], {type:'application/octet-stream'}))
  link.download = filename
  document.body.append(link)
  link.click()
  link.remove()
  setTimeout(() => URL.revokeObjectURL(link.href), 30000)
  result.textContent = '已生成「' + filename + '」，请复制到 Playlists/。'
})
