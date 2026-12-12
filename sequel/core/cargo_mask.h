#ifndef GH_CARGO_MASK_H
#define GH_CARGO_MASK_H
/* These masks track the same ordered pairs as the scalar traversal. A
   stationary source only needs moving partners until an impulse changes it.
   A pair can change both velocities and HP: refresh both bits immediately. */
static inline int gh_phys_masked_pairs(GhPhysics *p,unsigned live,unsigned moving){
    int active=0;
    for(unsigned sources=live;sources;sources&=sources-1u){
        unsigned i=(unsigned)__builtin_ctz(sources),a_bit=1u<<i;
        if(!(live&a_bit))continue;
        GhBody *a=&p->props[i];
        unsigned later=live&~(a_bit|(a_bit-1u));
        while(later && a->hp){
            unsigned candidates=a->vx?later:later&moving;
            if(!candidates)break;
            unsigned j=(unsigned)__builtin_ctz(candidates),b_bit=1u<<j;
            /* The omitted earlier partners had zero relative velocity at
               their turn. Never revisit them if this contact wakes a. */
            later&=~(b_bit|(b_bit-1u));
            GhBody *b=&p->props[j];
            int rel=a->vx-b->vx;
            if(!rel)continue;
            int dx=b->x-a->x,dy=b->y-a->y;
            if(gh_phys_abs(dx)>(a->size+b->size)*GH_PHYS_Q ||
               gh_phys_abs(dy)>8*GH_PHYS_Q ||
               (dx>0&&rel<0)||(dx<0&&rel>0))continue;
            int av=a->vx,bv=b->vx;
            a->vx=(int16_t)((av+3*bv)/4);b->vx=(int16_t)((bv+3*av)/4);
            if(gh_phys_abs(rel)>=32){
                if(--a->hp==0)gh_phys_break_prop(p,a,rel>0?-1:1);
                if(--b->hp==0)gh_phys_break_prop(p,b,rel>0?1:-1);
            }
            moving&=~(a_bit|b_bit);
            if(a->hp){if(a->vx)moving|=a_bit;}else live&=~a_bit;
            if(b->hp){if(b->vx)moving|=b_bit;}else live&=~b_bit;
            active=1;
        }
    }
    return active;
}
#endif
