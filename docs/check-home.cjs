const { chromium } = require('playwright')
const assert = require('node:assert/strict')
const { pathToFileURL } = require('node:url')
const fs = require('node:fs')

;(async () => {
  const browser = await chromium.launch({channel:'chrome'})
  try {
    fs.mkdirSync('output', {recursive:true})
    for (const width of [1366, 390, 320]) {
      const page = await browser.newPage({viewport:{width, height:850}})
      const errors = []
      page.on('pageerror', error => errors.push(error.message))
      const asset = {name:'Orbit-beta1.2.3.zip', state:'uploaded'}
      await page.route(/^https?:/, route => width === 320 ? route.abort() :
        route.fulfill({json:{tag_name:'v1.2.3', assets:width === 390 ? [] : [asset]}}))
      await page.goto(pathToFileURL('site/index.html').href, {waitUntil:'networkidle'})
      const releases = 'https://github.com/y7ut/Orbit/releases'
      assert.equal(await page.locator('#download').getAttribute('href'),
        width === 1366 ? releases + '/download/v1.2.3/' + asset.name : releases)
      await page.screenshot({path:'output/home-' + width + '.png',fullPage:true})
      assert.equal(await page.locator('img').count(), 4)
      const screenshots = await page.locator('img').evaluateAll(images => images.map(img => img.src))
      for (const url of screenshots) {
        const png = fs.readFileSync(new URL(url))
        assert.equal(png.readUInt32BE(16), 360)
        assert.equal(png.readUInt32BE(20), 360)
        assert.equal(png[25], 2, 'Expected opaque RGB screenshot: ' + url)
      }
      assert(await page.evaluate(() => [...document.images].every(img => img.naturalWidth === 360)))
      assert(await page.evaluate(() => document.documentElement.scrollWidth <= innerWidth))
      assert.equal(await page.evaluate(() => document.getAnimations().length), 0)
      await page.locator('nav a[href="#install"]').click()
      assert(page.url().endsWith('#install'))
      assert.deepEqual(errors, [])
      await page.close()
      console.log('PASS', width)
    }
  } finally { await browser.close() }
})()
