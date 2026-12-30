async page=>{
 const box=await page.locator('#screen').boundingBox()
 const x=box.x+box.width/2,y=box.y+box.height/2
 for(const angle of [0,90,180,270]){
  await page.selectOption('#rotation',String(angle))
  await page.evaluate(()=>{active=library[0];playAt(1)})
  const r=-angle*Math.PI/180
  const deg=await page.locator('#screen').evaluate(el=>parseFloat(el.style.rotate)||0)
  if((deg+angle)%360!==0)throw Error('display '+angle)
  await page.mouse.move(x,y)
  await page.mouse.down()
  await page.mouse.move(x+90*Math.sin(r),y-90*Math.cos(r),{steps:6})
  await page.mouse.up()
  await page.waitForSelector('#lyric')
 }
 return 'PASS player to lyrics by physical swipe in all four orientations'
}
