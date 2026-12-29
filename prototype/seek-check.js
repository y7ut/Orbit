async page=>{
 await page.goto(page.url()+'#seek')
 await page.waitForSelector('#progress')
 const b=await page.locator('#screen').boundingBox(),m=page.mouse
 const move=(x,y)=>m.move(b.x+b.width*x/360,b.y+b.height*y/360)
 const check=async (fraction,visible=false)=>{
  const state=await page.evaluate(()=>[elapsed/current().duration,playing,!$('scrub').hidden])
  if(Math.abs(state[0]-fraction)>.005||state[1]||state[2]!==visible)throw Error(JSON.stringify(state))
 }
 await check(1/3)
 await move(340,180);await m.down()
 for(let i=1;i<=12;i++){
  const a=i*Math.PI/24
  await move(180+160*Math.cos(a),180+160*Math.sin(a))
 }
 await check(1/3+1/4,true);await m.up();await check(1/3+1/4)
 await move(180,180);await m.click(b.x+b.width/2,b.y+b.height/2)
 await page.waitForSelector('#controls',{state:'hidden'})
 await move(310,180);await m.down();await move(315,180);await page.waitForTimeout(320)
 await check(1/3+1/4,true)
 await move(180,45);await m.up();await check(1/3)
 await move(310,180);await m.down();await page.waitForTimeout(320)
 await move(310,183);await m.up();await check(1/3)
 return 'PASS paused direct seek, held reverse, quarter turns, jitter and no-op release'
}
