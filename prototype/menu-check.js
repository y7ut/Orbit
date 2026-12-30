async page=>{
 const click=id=>page.locator('#'+id).click()
 const screen=page.locator('#screen')
 const check=async expr=>{if(!await page.evaluate(expr))throw Error(expr)}
 const drag=async (from,to)=>{
  const {x,y,width:w}=await screen.boundingBox()
  await page.mouse.move(x+w/2,y+w*from)
  await page.mouse.down()
  await page.mouse.move(x+w/2,y+w*to,{steps:10})
  await page.mouse.up()
 }
 const shot=name=>page.locator('#case').screenshot({path:'menu-'+name+'.png'})
 await click('back');await shot('start')
 await check("['now','local','people','toMix','toRoam'].every(id=>$(id).offsetTop+$(id).offsetHeight<=$('sources').clientHeight)")
 await drag(.7,.22);await check("page===4&&$('sources').scrollTop>=100")
 await shot('end')
 await click('scan');await shot('settings')
 await check("$('settingsList').scrollHeight===$('settingsList').clientHeight")
 await drag(.66,.35);await check("page===7&&!updating")
 await click('close');await check('page===0')
 return 'PASS five visible rows, scroll main menu, drag suppression and pinned back'
}
