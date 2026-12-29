async page=>{
 await page.reload()
 const button=name=>page.getByRole('button',{name,exact:true}).click()
 const pick=async n=>{
  await button('曲目列表')
  await page.locator('.row').nth(n).click()
  await button('歌词')
  await page.locator('#match').click()
 }
 await pick(0)
 await page.locator('#retry').click()
 await page.waitForTimeout(600)
 if(await page.locator('#network').inputValue()!=='on')throw Error('offline after retry')
 await page.locator('#back').click()
 await pick(2)
 await page.waitForTimeout(600)
 if(await page.locator('#retry').count()||await page.locator('#network').inputValue()!=='on')throw Error('disconnected')
 return 'PASS match, back, new track, reuse Wi-Fi'
}
