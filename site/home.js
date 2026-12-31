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
