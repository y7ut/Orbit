async page=>{
 const test=async x=>{if(!await page.evaluate(x))throw Error(x)}
 const click=id=>page.locator('#'+id).click()
 await click('back');await click('toRoam');await click('handle');await click('toRoam')
 await test("pace===1&&$('pace').innerText.includes('标准')")
 await click('pace');await test("pace===2&&$('pace').innerText.includes('快')")
 await click('pace');await test("pace===0&&$('pace').innerText.includes('慢')")
 await click('pace');await test("pace===1")
 await click('motion');await click('light');await test('!drift&&!spot')
 await click('remix');await test("!!$('field')")
 await page.evaluate(()=>{active=library[0];playAt(0)})
 await click('full');await click('toggle')
 await page.waitForTimeout(3650)
 await test("!playing&&!$('controls').hidden")
 await click('toggle')
 await page.keyboard.press('ArrowUp');await page.keyboard.press('ArrowDown')
 await test("playing&&!$('controls').hidden")
 await page.waitForTimeout(3450)
 await test("!$('controls').hidden")
 await click('full');await test("$('controls').hidden")
 return 'PASS three drift speeds, manual controls across pause/play, lyrics and roam settings'
}
