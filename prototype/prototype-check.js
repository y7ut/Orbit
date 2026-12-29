async page => {
 const errors=[]
 page.on('pageerror',e=>errors.push(e.message))
 await page.reload()
 const click=async s=>page.locator(s).click({timeout:1800})
 const verify=async s=>page.locator(s).waitFor({state:'visible',timeout:1800})
 const swipe=async (x,y,u,v)=>{
  const b=await page.locator('#screen').boundingBox()
  const move=(x,y,steps)=>page.mouse.move(b.x+x*b.width/360,b.y+y*b.height/360,{steps})
  await move(x,y,1);await page.mouse.down();await move(u,v,7);await page.mouse.up()
 }
 await swipe(180,12,180,130)
 for (let s of ['#wifi','#more','#cache','#limit','#clear','#confirm','#close','#update','#close'])await click(s)
 await click('#back');await click('#scan');await click('#close')
 // A 195px drag nearly lands exactly on a 198px slot, so it may
 // already have settled. Brake mid-snap in screen-relative coordinates.
 await swipe(250,160,162,160)
 const box=await page.locator('#screen').boundingBox()
 if(!await page.evaluate(()=>glide))throw Error('expected active glide')
 await page.mouse.click(box.x+box.width/2,box.y+box.height/2)
 if(await page.evaluate(()=>glide||page!==0))throw Error('brake opened album')
 await verify('#info')
 await page.getByRole('button',{name:'信息',exact:true}).click()
 await verify('#album')
 await click('#album')
 await verify('#detail')
 await swipe(70,180,220,180)
 await verify('#album')
 await page.getByRole('button',{name:'专辑列表',exact:true}).click()
 await page.selectOption('#size','0')
 await swipe(180,12,180,130)
 await verify('#prefs')
 await click('#close')
 await verify('#blank')
 await page.selectOption('#size','12')
 if(errors.length)throw Error(errors.join(','))
 return 'PASS settings, cache, volume, refresh, brake, album, zero albums'
}
