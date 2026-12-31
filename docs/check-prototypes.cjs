// Run from the project root with Playwright and Chrome installed.
const {chromium}=require('playwright'),fs=require('fs'),path=require('path'),{pathToFileURL}=require('url')
const root=path.resolve(__dirname,'..'),current='prototype'
const snapshots=['prototype/prototype.html']
const out=path.join(root,'output/playwright')
fs.mkdirSync(path.join(out,'build'),{recursive:true})
process.chdir(out)
;(async()=>{
 const browser=await chromium.launch({channel:'chrome',headless:true})
 try {
  for(const entry of process.argv.slice(2).length?process.argv.slice(2):[...snapshots,'menu','song','playlists','queue','browse','covers','volume','playback','seek','highlight','rotation','prototype','artists','manual','roam','selection','text','wall','wifi','sync']){
   const smoke=entry.endsWith('.html'),file=smoke?entry:current+'/prototype.html'
   const p=await browser.newPage({viewport:{width:1280,height:900}})
   p.setDefaultTimeout(3500)
   const errors=[]
   p.on('pageerror',e=>errors.push(e.message))
   await p.route(/^https?:/,r=>{errors.push('External request blocked');return r.abort()})
   try{
    await p.goto(pathToFileURL(path.join(root,file)).href)
    let result
    if(smoke){
     await p.locator('#screen').waitFor()
     const title=await p.title()
     if(!title.includes('Beta '+fs.readFileSync(path.join(root,'VERSION'),'utf8').trim()+' ·'))throw Error(title)
     if(!await p.locator('#screen').evaluate(s=>s.childElementCount>0&&s.clientHeight>0))throw Error('empty screen')
     result='PASS '+title
    }else{
     const source=fs.readFileSync(path.join(root,current,entry+'-check.js'),'utf8')
     result=await require('vm').runInThisContext('('+source+')')(p)
    }
    if(errors.length)throw Error(errors.join(','))
    console.log(entry,result)
   }catch(e){console.log(entry,'FAIL',e.message.slice(0,320));process.exitCode=1}
   finally{await p.close()}
  }
 }finally{await browser.close()}
})()
