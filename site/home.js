const screenView = document.querySelector('.screen')
const readout = screenView.querySelector('.readout')
const frames = [
  ['', '播放', readout.innerHTML],
  ['lyrics', '歌词', '<small>穿过橘色的云</small><strong>沿海岸慢慢走</strong><small>等星光落满衣袖</small>'],
  ['wall', '漫游', '']
]
let position = 0
document.querySelectorAll('button').forEach((button, index) => {
  button.onclick = () => {
    position = (position + (index ? 1 : -1) + frames.length) % frames.length
    const [mode, label, content] = frames[position]
    screenView.className = 'screen ' + mode
    screenView.querySelector('.scene').innerHTML = mode === 'wall' ? '<i></i>'.repeat(9) : ''
    readout.innerHTML = content
    document.querySelector('figcaption span').textContent = '0' + (position + 1) + ' / 03　' + label + '示意'
  }
})

async function latest() {
  const response = await fetch('https://api.github.com/repos/y7ut/Orbit/releases/latest')
  if (!response.ok) return
  const {tag_name: tag, assets} = await response.json()
  if (!/^v\d+\.\d+\.\d+$/.test(tag)) return
  const zip = 'Orbit-beta' + tag.slice(1) + '.zip'
  if (!assets.some(asset => asset.name === zip && asset.state === 'uploaded')) return
  const download = document.querySelector('#download')
  const notes = document.querySelector('#notes')
  download.href = notes.href + '/download/' + tag + '/' + zip
  download.querySelector('b').textContent = '下载 Orbit ' + tag
  notes.href += '/tag/' + tag
  notes.textContent = '版本说明与 SHA-256 ↗'
}
latest().catch(() => {}) // Offline or rate-limited: keep the static Releases links.
