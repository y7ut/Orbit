async page=>{
 const errors=[]
 page.on('pageerror',e=>errors.push(e.message))
 await page.reload()
 async function check(selector){
   await page.waitForTimeout(700)
   if(await page.locator('.rolling').count())throw Error('early scroll')
   await page.waitForTimeout(850)
   const px=await page.locator(selector+' .rolling i').evaluate(el=>new DOMMatrix(getComputedStyle(el).transform).m41,null,{timeout:1500})
   if(px>=0||await page.locator('.rolling').count()!==1)throw Error('expected one scroll')
 }
 await check('#info')
 await page.locator('#a0').click()
 await check('.row.focus')
 await page.locator('#detail').evaluate(list=>list.scrollTop=54)
 await page.waitForTimeout(100)
 if(await page.locator('.rolling').count())throw Error('focus not cleared')
 await page.locator('.row').nth(1).click()
 await page.getByRole('button',{name:'歌词',exact:true}).click()
 const lyric=page.locator('#lyric strong')
 if(!await lyric.evaluate(e=>e.clientHeight>parseFloat(getComputedStyle(e).lineHeight)&&e.scrollWidth<=e.clientWidth))throw Error('lyric wrap')
 await page.waitForTimeout(1400)
 await page.waitForTimeout(2900)
 if(await page.locator('.rolling').count())throw Error('lyric reset')
 if(errors.length)throw Error(errors.join(','))
 return 'PASS delayed album, center only, focus change, lyric and reset'
}
