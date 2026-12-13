const assert=require("node:assert/strict");
const vm=require("node:vm"),fs=require("node:fs");
const normals=vm.runInNewContext(fs.readFileSync(__dirname+"/../web/market_art.js","utf8")+"\nmarketNormals");
for(const layer of [1,4,5,6,7,16,20,22,23,24,25]){
  const rg=normals(layer);
  assert.equal(rg.length,128*128*2);
  assert(rg.some(x=>x<115) && rg.some(x=>x>141));
  for(let i=0;i<rg.length;i+=2)assert((rg[i]-128)**2+(rg[i+1]-128)**2<127**2);
  assert.deepEqual(rg,normals(layer));
}
assert.equal(normals(1)[2*(40*128+30)],128); // smooth glass
assert.equal(normals(9),null); // keep printed signs flat
console.log("Surface normals pass slope, material, glass and repeatability checks.");
