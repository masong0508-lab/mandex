#ifndef GH_INVITATION_PROFILE_H
#define GH_INVITATION_PROFILE_H
/* The original Mandex sprite is the silhouette authority in both gameplay
   and the new covered conversational shots. Never replace it with a
   widening trapezoid. The guest has a separately authored, narrower
   chest/waist contour with the same proportions as his small sprite. */
static const char *const body_cel[] = {
    "   ###dd###     ",
    "  #mmsssssmm#   ",
    " #mmssllsllsm#  ",
    " #dmslsssssss#  ",
    "#ddsssmsmsmsms# ",
    "#dssssssssssss# ",
    "#dsssdmbsmmbss# ",
    "#dmssmssmsssss# ",
    " #dmsssssssllss#",
    " #dmsssssllllss#",
    " #dmmssssllllss#",
    " #dmmsssmsssss# ",
    "  #dmsssdsssss# ",
    "  #dmmssssssm#  ",
    "   #ddmmssmd#   ",
    "    ##dddd##    "
};
static const char *const guest_body_cel[]={
    "    ###dd##     ",
    "   #mmsssmm#    ",
    "  #mmssllssm#   ",
    " #dmslssssssm#  ",
    " #dsssmsmssms#  ",
    " #dssssssssss#  ",
    " #dssdmssmsss#  ",
    " #dmssmssmsss#  ",
    "  #dmssssllsss# ",
    "  #dmsssllssms# ",
    "  #dmmsssslls#  ",
    "  #dmmssmssss#  ",
    "   #dmsssdss#   ",
    "   #dmmsssm#    ",
    "    #ddmmd#     ",
    "     ##dd#      "
};
enum { GH_INV_BODY_ROWS=16 };
typedef struct { int left,right; } GhInvSpan;
static inline GhInvSpan gh_inv_row(const char *row){
    int l=0,r=0;
    while(row[l]==' ')++l;
    for(int i=l;row[i];++i)if(row[i]!=' ')r=i+1;
    return (GhInvSpan){l,r};
}
static inline int gh_inv_mix(int a,int b,int n,int d){
    return (a*(d-n)+b*n+d/2)/d;
}
/* At portrait scale interpolate the authored silhouette between row
   centers, instead of enlarging the outline into four-pixel stair steps.
   Preserve the original row at street scale and never extrapolate. */
static inline int gh_inv_neighbor(int j,int sub,int sy,int *n){
    int half=sy/2,neighbor=j;
    *n=0;
    if(sub<half && j>0){neighbor=j-1;*n=half-sub;}
    else if(sub>=half && j+1<GH_INV_BODY_ROWS){neighbor=j+1;*n=sub-half;}
    return neighbor;
}
static inline GhInvSpan gh_inv_interpolate(GhInvSpan a,GhInvSpan b,int n,int sx,int sy){
    return (GhInvSpan){
        gh_inv_mix(a.left*sx,b.left*sx,n,sy),
        gh_inv_mix(a.right*sx,b.right*sx,n,sy)
    };
}
static inline GhInvSpan gh_inv_scan(const char *const *rows,int y,int sx,int sy){
    int j=y/sy,n;
    int neighbor=gh_inv_neighbor(j,y%sy,sy,&n);
    return gh_inv_interpolate(gh_inv_row(rows[j]),gh_inv_row(rows[neighbor]),n,sx,sy);
}
static inline GhInvSpan gh_inv_scan_cached(const GhInvSpan *spans,int y,int sx,int sy){
    int j=y/sy,n;
    int neighbor=gh_inv_neighbor(j,y%sy,sy,&n);
    return gh_inv_interpolate(spans[j],spans[neighbor],n,sx,sy);
}
/* Waist wrap is a rounded overlap across the two hip anchors, not a
   separate rectangular pelvis. Widths are in original street pixels. */
static inline int gh_inv_wrap_width(int guest,int row){
    static const uint8_t widths[7]={10,13,15,15,14,12,10};
    return widths[row]-(guest?2:0);
}
#endif
