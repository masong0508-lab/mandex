const CONTRACT_START=1110,CONTRACT_DATA=/* EMBED CONTRACT DATA */;
const CONTRACT_KINDS=['','walker','thrower','bat','shield','sprinter','boss','healer'];
const CONTRACT_POWERS=['','beans','towel','splat','turbo','quake','breaker'];
const CONTRACT_TUBE_COLORS=['#ff9a3c','#4fd0ff','#8cff5a'];
const CONTRACTS=CONTRACT_DATA.map((d,id)=>({
  name:d.name,tip:d.tip,brief:d.brief,men:d.men,walk:d.walk,contractId:id,
  bonusPower:CONTRACT_POWERS[d.power],build(){
    let houses=0;
    for(const [op,...a] of d.ops){
      switch(op){
      case 'h':{
        const [x,g,w,floors,fh,wt,ft,wall,floor,roof,gable,crenel]=a;
        const paper=d.paper||['#e8d3a8','#d8e0e8','#e8d8e8','#dce6cf'][houses++&3];
        house({x,g,w,floors,fh,wt,ft,wall,floor,roof,gable,crenel,paper});break;
      }
      case 'r':rect(...a);break;
      case 't':tgt(a[0],a[1],CONTRACT_KINDS[a[2]],a[3]);break;
      case 'p':pads.push({x:a[0]*V,y:a[1]*V,w:a[2]*V});break;
      case 'u':tube(CONTRACT_TUBE_COLORS[tubes.length],a[0]*V,a[1]*V,a[2]*V,a[3]*V,0);break;
      case 'm':mound(...a);break;
      case 'n':tnt(...a);break;
      }
    }
  }
}));
