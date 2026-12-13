const {chromium}=require('playwright');
const path=require('node:path'),assert=require('node:assert/strict');
(async()=>{
  const browser=await chromium.launch({executablePath:process.env.CHROMIUM||'/usr/bin/chromium',args:['--enable-unsafe-swiftshader']});
  try{
    const page=await browser.newPage({viewport:{width:1600,height:900}});
    const errors=[];
    page.on('pageerror',e=>errors.push(e.message));
    await page.setContent(require('node:fs').readFileSync(path.resolve(__dirname,'../web/index.html'),'utf8'));
    await page.evaluate(()=>{
      for(const cel of [true,false]){
        CEL_ACTIVE=cel;buildBG();
        if(!bgB.width)throw Error('Missing city layer');
      }
    });
    assert.deepEqual(errors,[]);
    await page.goto('about:blank');
    await page.addScriptTag({path:path.resolve(__dirname,'../sequel/web/market_art.js')});
    for(const memory of [4,8]){
      const result=await page.evaluate(memory=>{
        Object.defineProperty(navigator,'deviceMemory',{value:memory,configurable:true});
        const gl=document.createElement('canvas').getContext('webgl2');
        marketTiles(gl);
        const target=gl.TEXTURE_2D_ARRAY,tex=gl.getParameter(gl.TEXTURE_BINDING_2D_ARRAY);
        const levels=gl.getTexParameter(target,gl.TEXTURE_IMMUTABLE_LEVELS);
        gl.bindFramebuffer(gl.FRAMEBUFFER,gl.createFramebuffer());
        const px=new Uint8Array(4);
        for(let i=0;i<27;i++){
          gl.framebufferTextureLayer(gl.FRAMEBUFFER,gl.COLOR_ATTACHMENT0,tex,levels-1,i);
          gl.readPixels(0,0,1,1,gl.RGBA,gl.UNSIGNED_BYTE,px);
          if(px[3]!==255)throw Error('Incomplete layer '+i);
        }
        return [levels,gl.getError()];
      },memory);
      assert.deepEqual(result,[memory===8?10:9,0]);
    }
    console.log('Both skyline styles and all 27 layers at 256 and 512 passed');
  }finally{await browser.close()}
})().catch(e=>{console.error(e);process.exitCode=1});
