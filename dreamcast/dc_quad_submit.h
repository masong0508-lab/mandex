#ifndef MX_DC_QUAD_SUBMIT_H
#define MX_DC_QUAD_SUBMIT_H
/* Include after the KallistiOS vertex declarations. Each strip is four
 * 32-byte commands. Align the complete packet to a store-queue boundary. */
#ifndef MX_DC_BATCH_QUADS
#ifdef __sh__
#define MX_DC_BATCH_QUADS 1
#else
#define MX_DC_BATCH_QUADS 0
#endif
#endif
#define DC_QUAD_PACKET(name) pvr_vertex_t name[4] __attribute__((aligned(32)))
static inline pvr_vertex_t dc_make_vertex(float x,float y,float z,float u,float v,uint32 c,int eol){
    pvr_vertex_t p;
    p.flags=eol?PVR_CMD_VERTEX_EOL:PVR_CMD_VERTEX;
    p.x=x;p.y=y;p.z=z;p.u=u;p.v=v;p.argb=c;p.oargb=0;
    return p;
}
static inline void dc_submit_quad(pvr_vertex_t *q){
#if MX_DC_BATCH_QUADS
    pvr_prim(q,4*sizeof *q);
#else
    for(int i=0;i<4;i++)pvr_prim(q+i,sizeof *q);
#endif
}
static inline void dc_submit_rect(float x,float y,float w,float h,float z,
                           float u0,float v0,float u1,float v1,uint32 ct,uint32 cb){
    DC_QUAD_PACKET(q);
    q[0]=dc_make_vertex(x,y,z,u0,v0,ct,0);
    q[1]=dc_make_vertex(x+w,y,z,u1,v0,ct,0);
    q[2]=dc_make_vertex(x,y+h,z,u0,v1,cb,0);
    q[3]=dc_make_vertex(x+w,y+h,z,u1,v1,cb,1);
    dc_submit_quad(q);
}
#endif
