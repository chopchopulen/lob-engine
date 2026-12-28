"""Open every dashboard page in headless Chrome from file://, save a screenshot
and fail on any script error, empty chart or horizontal overflow."""
import json, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
from mm_common import *

CHROME = "/Applications/Google Chrome.app/Contents/MacOS/Google Chrome"
PAGES = ["index", "replay", "heatmap", "queue", "mm", "ofi", "classify", "execution", "replication", "checks"]
NODE = r"""
const p=require('puppeteer-core');(async()=>{const [,,chrome,out,w,...pages]=process.argv;
const b=await p.launch({executablePath:chrome,headless:true,args:['--allow-file-access-from-files']});let bad=0;
const one=async u=>{const g=await b.newPage();g.setDefaultTimeout(20000);const errs=[];g.on('pageerror',e=>errs.push(e.message));g.on('requestfailed',r=>errs.push('request '+r.url()));
g.on('request',r=>{if(!/^(file|data|blob):/.test(r.url()))errs.push('network '+r.url())});
await g.setViewport({width:+w,height:900});await g.goto('file://'+u,{waitUntil:'load'});await new Promise(r=>setTimeout(r,900));
const info=await g.evaluate(()=>({plots:[...document.querySelectorAll('.plot')].map(e=>[e.id,(e.data||[]).reduce((n,t)=>n+((t.x||t.y||[]).length),0)]),
dates:[...document.querySelectorAll('.plot')].filter(e=>e._fullLayout&&e._fullLayout.xaxis.type=='date').map(e=>e.id),over:document.documentElement.scrollWidth-innerWidth,nan:/NaN|undefined|n\/a ±/.test(document.querySelector('main').innerText),tables:[...document.querySelectorAll('.scroll')].filter(e=>!e.innerText.trim()&&!e.closest('details')).length}));
const n=u.split('/').pop().replace('.html','');
if(n=='replay'){const c=()=>g.$eval('#clock',e=>e.textContent);const a=await c();await g.click('#play');await new Promise(r=>setTimeout(r,1500));if(a===await c())errs.push('play did not advance');await g.click('#play');}
for(const s of await g.$$('select')){const vals=await s.$$eval('option',o=>o.map(x=>x.value));for(const v of vals){await s.select(v);}await s.select(vals[0]);}
await g.screenshot({path:`${out}/${n}_${w}.png`,fullPage:true});
const empty=info.plots.filter(x=>!x[1]).map(x=>x[0]);if(errs.length||empty.length||info.over>0||info.nan||info.tables||info.dates.length)bad=1;
console.log(n,w,JSON.stringify({plots:info.plots.length,empty,over:info.over,nan:info.nan,dates:info.dates,emptyTables:info.tables,errs}));await g.close();};
for(const u of pages){try{await one(u)}catch(e){bad=1;console.log('FAILED',u.split('/').pop(),e.message)}}
await b.close();process.exit(bad)})();
"""


def main():
    out = Path(sys.argv[1]); out.mkdir(parents=True, exist_ok=True)
    js = ROOT / "node_modules/.shot.js"; js.write_text(NODE)
    urls = [str(ROOT / f"dashboard/{p}.html") for p in PAGES]
    # One tab per browser (background tabs are throttled), four browsers at once.
    jobs = [(w, urls[i::2]) for w in (1360, 420) for i in range(2)]
    with ThreadPoolExecutor(4) as ex:
        rs = list(ex.map(lambda j: subprocess.run(["node", str(js), CHROME, str(out), str(j[0]), *j[1]], capture_output=True, text=True, timeout=150), jobs))
    for r in rs: print(r.stdout, r.stderr[-800:])
    sys.exit(max(r.returncode for r in rs))


if __name__ == "__main__":
    main()
