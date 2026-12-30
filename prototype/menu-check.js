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
 const typography=async (id,height)=>check("getComputedStyle($('"+id+"')).fontSize==='18px'&&getComputedStyle($('"+id+"')).fontWeight==='400'&&$('"+id+"').offsetHeight==="+height)
 await click('back');await shot('start');await typography('people',49)
 await check("['now','local','people','toMix','toRoam'].every(id=>$(id).offsetTop+$(id).offsetHeight<=$('sources').clientHeight)")
 await check("document.querySelector('#sources.moreBelow:not(.moreAbove)')&&!document.querySelector('.menuArc')&&$('scan').offsetTop+22<$('sources').clientHeight&&$('scan').offsetTop+$('scan').offsetHeight>$('sources').clientHeight")
 await drag(.65,.51);await page.waitForSelector('#sources.moreAbove.moreBelow')
 await shot('middle')
 await drag(.7,.22);await page.waitForSelector('#sources.moreAbove:not(.moreBelow)')
 await check("page===4&&$('exit').getBoundingClientRect().bottom<=$('sources').getBoundingClientRect().bottom")
 await shot('end')
 await click('scan');await shot('settings');await typography('wifi',50)
 await check("getComputedStyle($('settingsList')).maskImage==='none'&&$('settingsList').scrollHeight===$('settingsList').clientHeight")
 await drag(.66,.35);await check("page===7&&!updating")
 await click('close');await check('page===0')
 return 'PASS 18px regular, five visible rows, partial sixth row, edge fades, drag suppression and pinned back'
}
