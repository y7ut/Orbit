async page=>{
 await page.reload()
 const button=name=>page.getByRole('button',{name,exact:true}).click()
 const pick=async i=>{
  await button('曲目列表')
  await page.locator('.row').nth(i).click()
  await page.locator('#disc').waitFor()
 }
 const time=()=>page.locator('#disc').evaluate(e=>-parseFloat(e.style.animationDelay))
 await pick(0)
 await page.waitForTimeout(2100)
 await pick(0)
 const at=await time()
 if(at<2||await page.locator('#toggle').getAttribute('aria-label')!=='暂停')throw Error('restart')
 await page.keyboard.press('Space')
 await pick(0)
 if(await time()<at||await page.locator('#toggle').getAttribute('aria-label')!=='播放')throw Error('pause changed')
 await pick(2)
 if(await time()!==0)throw Error('new song did not start')
 await button('歌词')
 const clean=async()=>{
  const text=await page.locator('#screen').innerText()
  if(/LRCLIB|仅查询|保持连接|连接后保持/.test(text))throw Error(text)
 }
 await clean()
 await page.locator('#match').click()
 await clean()
 await page.locator('#retry').click()
 await page.locator('.choice').first().waitFor()
 await clean()
 return 'PASS playing, paused, new track and clean lyric prompts'
}
