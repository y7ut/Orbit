const { chromium } = require('playwright')
const assert = require('node:assert/strict')
const { pathToFileURL } = require('node:url')
const fs = require('node:fs')

;(async () => {
  const browser = await chromium.launch({channel:'chrome'})
  try {
    fs.mkdirSync('output', {recursive:true})
    for (const width of [1366, 900, 768, 390, 320]) {
      const page = await browser.newPage({viewport:{width, height:850}})
      const errors = []
      page.on('pageerror', error => errors.push(error.message))
      const asset = {name:'Orbit-beta1.2.3.zip', state:'uploaded'}
      await page.route(/^https?:/, route => width === 320 ? route.abort() :
        width === 390 ? route.fulfill({status:403}) :
        width === 768 ? route.fulfill({json:{tag_name:'v0.7.9', assets:[{name:'Orbit-beta0.7.9.zip',state:'uploaded'}]}}) :
        route.fulfill({json:{tag_name:'v1.2.3', assets:width === 1366 ? [asset] : []}}))
      await page.goto(pathToFileURL('site/index.html').href, {waitUntil:'networkidle'})
      const releases = 'https://github.com/y7ut/Orbit/releases'
      assert.equal(await page.locator('#download').getAttribute('href'),
        width === 1366 ? releases + '/download/v1.2.3/' + asset.name :
          releases + '/download/v0.7.10/Orbit-beta0.7.10.zip')
      assert.equal(await page.locator('#download b').innerText(),
        width === 1366 ? '下载 Orbit v1.2.3' : '下载 Orbit v0.7.10')
      await page.screenshot({path:'output/home-' + width + '.png',fullPage:true})
      assert.equal(await page.locator('#install .device').count(), 1)
      assert.equal(await page.locator('.hero img, .hero figure').count(), 0)
      const screenshots = await page.locator('img').evaluateAll(images => images.map(img => img.src))
      assert.equal(new Set(screenshots).size, 7)
      for (const url of new Set(screenshots)) {
        const png = fs.readFileSync(new URL(url))
        assert.equal(png.readUInt32BE(16), 360)
        assert.equal(png.readUInt32BE(20), 360)
        assert.equal(png[25], 2, 'Expected opaque RGB screenshot: ' + url)
      }
      assert(await page.evaluate(() => [...document.images].every(img => img.naturalWidth === 360)))
      assert(await page.evaluate(() => document.documentElement.scrollWidth <= innerWidth))
      assert.equal(await page.evaluate(() => document.getAnimations().length), 0)
      await page.locator('nav a[href="#create"]').click()
      assert(page.url().endsWith('#create'))
      assert.equal(await page.locator('#features #playlists').count(), 1)
      assert.equal(await page.locator('#playing article').count(), 3)
      const input = page.locator('#playlist-name')
      assert.equal(await input.getAttribute('placeholder'), '空房间')
      assert.equal(await input.inputValue(), '')
      assert.match(await page.locator('#create .playlist-tip').innerText(), /空房间.jpg.*空房间.m3u8/)
      assert.match(await page.locator('#create .playlist-tip').innerText(), /Claude Code.*ChatGPT.*豆包/)
      const submit = page.locator('#playlist-form button')
      const downloads = []
      page.on('download', file => downloads.push(file))
      for (const invalid of ['   ', '.m3u8', 'a/b', '._hidden', 'CON', '歌'.repeat(84)]) {
        await input.fill(invalid)
        await submit.click()
        assert.equal(await input.getAttribute('aria-invalid'), 'true')
      }
      for (const [value, name] of [['空房间','空房间'],['我的收藏','我的收藏'],['  深夜 驾驶.M3U8  ','深夜 驾驶'],['jazz.m3u8.m3u8','jazz']]) {
        await input.fill(value)
        const waiting = page.waitForEvent('download', {timeout:3000})
        await submit.click()
        const download = await waiting
        assert.equal(download.suggestedFilename(), name + '.m3u8')
        assert.equal(fs.statSync(await download.path()).size, 0)
        if (name === '我的收藏') await download.saveAs('output/我的收藏.m3u8')
      }
      assert.equal(downloads.length, 4)
      assert(await page.evaluate(() => document.documentElement.scrollWidth <= innerWidth))
      await page.locator('nav a[href="#install"]').click()
      assert(page.url().endsWith('#install'))
      assert.deepEqual(errors, [])
      await page.close()
      console.log('PASS', width)
    }
  } finally { await browser.close() }
})()
