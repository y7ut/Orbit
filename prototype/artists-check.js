async page=>{
 await page.reload()
 const click=id=>page.locator('#'+id).click({timeout:2000})
 const check=async (id,text)=>{if((await page.locator('#'+id).innerText()).trim()!==text)throw Error(id+' expected '+text)}
 await click('back');await check('back','专辑列表');await click('people')
 await check('back','艺术家')
 if(await page.locator('#a0 img').count()!==4)throw Error('tiles')
 const c=await page.locator('#a0').boundingBox()
 await page.mouse.move(c.x+c.width/2,c.y+c.height/2)
 await page.mouse.down();await page.waitForTimeout(700);await page.mouse.up()
 await check('back','艺术家')
 await click('a0');await check('back','Mira Chen')
 await click('back');await check('back','Mira Chen')
 await click('people');await click('back');await click('local')
 await check('back','我的音乐')
 await click('a0');await page.locator('.row').nth(0).click()
 const time=()=>page.locator('#disc').evaluate(el=>el.getAnimations()[0].currentTime)
 await click('lock');await page.waitForTimeout(90);const t=await time()
 await page.waitForTimeout(400)
 if(await time()!==t)throw Error('rotation continued')
 await click('lock');await page.waitForTimeout(200)
 if(await time()<=t)throw Error('rotation frozen')
 return 'PASS artists, four covers, hold ignored, detail, both exits, power'
}
