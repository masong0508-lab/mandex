const assert=require("node:assert/strict");
const vm=require("node:vm"),fs=require("node:fs");
const normals=vm.runInNewContext(fs.readFileSync(__dirname+"/../web/market_art.js","utf8")+"\nmarketNormals");
for(const layer of [1,4,5,6,7,16,20,22,23,24,25,29,30,31]){
  const rg=normals(layer);
  assert.equal(rg.length,128*128*2);
  assert(rg.some(x=>x<115) && rg.some(x=>x>141));
  for(let i=0;i<rg.length;i+=2)assert((rg[i]-128)**2+(rg[i+1]-128)**2<127**2);
  assert.deepEqual(rg,normals(layer));
}
assert.equal(normals(1)[2*(40*128+30)],128); // smooth glass
for(const layer of [8,9,15,19,21,26,27,28])assert.equal(normals(layer),null);
// Opposite bevels must tilt away from the raised centre, including the
// periodic seam and the staggered joints on alternate courses.
const brick=normals(29),ceramic=normals(31),steel=normals(30);
const nx=(m,x,y)=>m[2*(y*128+x)]-128;
const ny=(m,x,y)=>m[2*(y*128+x)+1]-128;
assert(nx(brick,1,8)<-35 && nx(brick,126,8)>35);
assert(nx(brick,17,24)<-35 && nx(brick,14,24)>35);
assert.equal(nx(brick,16,8),0);
assert(ny(ceramic,32,1)<-25 && ny(ceramic,32,62)>25);
assert.equal(nx(ceramic,32,32),0);
assert(nx(steel,29,10)<-25 && nx(steel,34,10)>25);
const test=vm.runInNewContext(fs.readFileSync(__dirname+"/../web/market_art.js","utf8")+"\nreliefField");
for(const layer of [25,29,30,31]){
  const {normal,field}=test(layer);
  assert.deepEqual(Array.from(normal),Array.from(normals(layer)));
  assert.equal(field.length,128*128*2);
  for(let i=0;i<128*128;i++){
    const l=(i&~127)|((i-1)&127),r=(i&~127)|((i+1)&127);
    const slope=field[2*l]-field[2*r];
    if(Math.abs(slope)>5)assert(slope*(normal[2*i]-128)>0);
  }
}
console.log("Wrapping normals, height alignment, bevel direction and sign masks passed.");
