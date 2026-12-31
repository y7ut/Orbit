async page=>{
 await page.goto(page.url().split('#')[0]+'#song')
 await page.locator('#order').waitFor({timeout:2500})
 await page.locator('#screen').screenshot({path:'build/song-actions.png',animations:'disabled'})
 for(const name of ['顺序播放','专辑循环','单曲循环','随机播放']){
  const ok=await page.evaluate(name=>{
   const [a,b,c]=['addSong','order','queue'].map(id=>document.getElementById(id))
   return b.textContent===name&&b.scrollWidth===112&&b.offsetWidth===112&&
     [a,b,c].every(el=>el.offsetHeight===48)&&a.offsetWidth===48&&c.offsetWidth===48&&
     b.offsetLeft-a.offsetLeft===60&&c.offsetLeft-b.offsetLeft===124
  },name)
  if(!ok)throw Error(name+' layout')
  await page.click('#order')
 }
 await page.click('#addSong');await page.click('#dismiss');await page.click('#queue')
 await page.locator('#detail').waitFor()
 return 'PASS song actions, 12px gaps, four modes, add and queue'
}
