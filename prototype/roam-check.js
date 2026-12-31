async page=>{
 const errors=[]
 page.on('pageerror',e=>errors.push(e.message))
 await page.goto(page.url().split('#')[0]+'#roam')
 await page.reload()
 const test=async t=>{if(!await page.evaluate(t))throw Error(t)}
 const wait=t=>page.waitForTimeout(t),click=id=>page.locator('#'+id).click({timeout:1800})
 const m=page.mouse,at=async(x,y)=>{const r=await page.locator('#screen').boundingBox();return [r.x+x*r.width/360,r.y+y*r.height/360]}
 const shot=name=>page.locator('#screen').screenshot({path:'build/web-'+name+'.png'})
 await test("!!$('field')")
 await test("gridStride(73)===32&&field.stride===gridStride(library.length)")
 const start=await page.evaluate(()=>field.x)
 await wait(160);await test('field.x<'+start)
 await click('drift');await test('!drift');await shot('roam')
 await m.move(...await at(180,24));await m.down();await m.move(...await at(180,125),{steps:6});await m.up()
 await test("page===4&&!!$('local')");await click('back');await test("!!$('field')")
 await m.move(...await at(110,180));await m.down();await wait(600);await m.up();await test("page===1&&$('playAlbum').innerText.includes('播放专辑')")
 await shot('album-list');await click('playAlbum');await test("page===3&&playing&&track===0&&!!$('disc')")
 await page.evaluate(()=>{elapsed=45;show(1)})
 await click('playAlbum');await test("elapsed>=45&&playing&&!trip&&!document.querySelector('.flight')&&!$('full').getAnimations().length")
 await page.evaluate(()=>{playing=false;show(1)})
 await click('playAlbum');await test("elapsed>=45&&playing&&!trip&&!document.querySelector('.flight')&&!$('full').getAnimations().length")
 await page.evaluate(()=>show(0));await wait(410)
 await m.click(...await at(245,180))
 await wait(430);await test("page===3&&playing&&!!$('disc')&&!$('field')")
 await m.click(...await at(180,180));await shot('roam-controls')
 await m.move(...await at(90,165));await m.down();await m.move(...await at(240,165),{steps:6});await m.up();await wait(380)
 await test("!!$('field')")
 await click('drift');const returned=await page.evaluate(()=>field.x);await wait(100);await test('field.x<'+returned);await click('handle');await test("page===4");await shot('roam-menu');await click('local');await test("!!$('art')&&playing")
 await page.locator('#art button').first().click();await test("!!$('playAlbum')")
 await page.evaluate(()=>show(0));await click('back');await click('people');await page.locator('#art button').first().click();await page.locator('#art button').first().click();await test("!!$('playAlbum')")
 if(errors.length)throw Error(errors.join(','))
 return 'PASS immediate drift, album playback, resume, hold for list, tap to play, player, menu tap and pull, classic, artist'
}
