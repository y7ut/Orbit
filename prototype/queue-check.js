async page=>{
 const check=async expr=>{if(!await page.evaluate(expr))throw Error(expr+await page.evaluate(()=>JSON.stringify([page,document.querySelector(".open")?.outerHTML.slice(0,80),$("detail")?.scrollTop])))}
 await page.evaluate(()=>{openMixes();playMix(mixes[0],mixes[0].rows[4]);mode=2;show(3)})
 await check('document.querySelector(".number").textContent.startsWith("05 / 08")')
 await page.click('#addSong')
 await check('document.querySelectorAll("#choices span")[2].textContent===String(available(mixes[2]).length)')
 await page.click('#dismiss');await page.click('#queue')
 await check('listMix===queueMix&&$("detail").children[4].classList.contains("active")')
 await page.evaluate(()=>{removeEntry(4);$("confirmRemove").click();back();mode=2;show(3)})
 await check('playing&&!sourceNumber()&&!document.querySelector(".number").textContent.includes("/")')
 await page.evaluate(()=>{order=3;playMix(mixes[0]);skip(1,true);window.prev=historyTracks[0];window.left=future.slice();chooseMix(active,track);closeSheet();openMixes()})
 await check('future.length===left.length&&future.every((r,i)=>r===left[i])')
 await page.evaluate(()=>{skip(-1,false);show(1);renderList(0)})
 await check('entry===prev&&getComputedStyle($("detail").children[5]).visibility==="hidden"')
 const b=await page.locator('#screen').boundingBox()
 const x=b.x+b.width/2,y=b.y+b.height*350/360
 await page.mouse.click(x,y)
 await check("page===1")
 await page.mouse.down();await page.waitForTimeout(580);await page.mouse.up()
 await page.mouse.move(x,y);await page.mouse.down();await page.mouse.move(x-50,y,{steps:5});await page.mouse.up()
 await check('page===1&&!document.querySelector(".open")')
 return 'PASS duplicate row, detached info, valid count, shuffle history, bottom edge'
}
