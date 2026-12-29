async page=>{
 await page.reload()
 const b=await page.locator('#screen').boundingBox()
 const move=(x,y)=>page.mouse.move(b.x+b.width*x/360,b.y+b.height*y/360)
 const check=async (want,shown=false)=>{
  const actual=await page.locator('#art').getAttribute('data-current')
  if(actual!==String(want)||await page.locator('#index').isVisible()!==shown) throw Error('index '+actual+' expected '+want+' badge '+shown)
 }
 const drag=async(x,y,u,v,delay=360)=>{
  await move(x,y);await page.mouse.down()
  for(let i=1;i<=8;i++){await move(x+(u-x)*i/8,y+(v-y)*i/8);await page.waitForTimeout(26)}
  await page.mouse.up();await page.waitForTimeout(delay)
 }
 for(let count of [1,2,49]){
  await page.selectOption('#size',String(count))
  await drag(80,180,245,180);await check(count-1)
  await drag(345,180,190,180);await check(0)
 }
 await drag(100,180,260,180,15)
 await drag(100,180,260,180);await check(47)
 await drag(260,180,100,180,15)
 await drag(260,180,100,180);await check(0)
 await move(345,180);await page.mouse.down()
 for(let i=1;i<=9;i++){await move(180+165*Math.cos(i*Math.PI/36),180+165*Math.sin(i*Math.PI/36));await page.waitForTimeout(55)}
 await check(1,true);await page.mouse.up();await page.waitForTimeout(720);await check(1)
 await move(180,180);await page.mouse.down();await page.waitForTimeout(660);await page.mouse.up()
 await page.locator('#disc').waitFor({timeout:1200})
 if(await page.locator('#controls').isVisible())throw Error('unexpected controls')
 return 'PASS single, two, 49, radial swipe, tangent, counter fade, long press'
}
