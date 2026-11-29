const CONTRACT_FAMILIES=[
  {n:'Rowhouse Alley',tip:'Break the near house first',paper:'#e7cba4',h:[[43,22,2,9,2,1,1],[78,28,2,9,1,1,2]]},
  {n:'Brick Stacks',tip:'Cut the middle floor supports',paper:'#d7b9a3',h:[[61,38,4,10,2,1,3]]},
  {n:'Market Hall',tip:'Use the long wooden roof',paper:'#e5c4a8',h:[[44,28,1,13,1,1,1],[78,30,1,12,2,1,1]]},
  {n:'Twin Towers',tip:'Break one tower at a time',paper:'#c7d2da',h:[[43,25,4,9,2,1,2],[82,28,3,11,2,2,3]]},
  {n:'Freight Warehouse',tip:'Aim along the lower floor',paper:'#dccfac',h:[[49,58,2,13,1,1,2]]},
  {n:'Glass Apartments',tip:'Shatter the glass bays',paper:'#b8dce1',h:[[56,43,3,11,4,1,2]]},
  {n:'Rail Depot',tip:'Avoid the steel roof',paper:'#c9cacc',h:[[44,26,2,10,2,1,6],[79,31,1,13,1,2,6]]},
  {n:'Garden Court',tip:'Lob across the open courtyard',paper:'#c7dfaf',h:[[39,22,2,9,1,1,1],[91,22,2,10,2,1,1]]},
  {n:'Sandworks',tip:'Break the sand banks',paper:'#eed6ac',h:[[45,23,2,10,2,1,2],[84,27,2,11,1,1,1]],sand:[71,10,5]},
  {n:'High Rise',tip:'Hit the low floors first',paper:'#c3d4e4',h:[[71,34,5,9,2,1,3]]},
  {n:'Terrace Steps',tip:'Work upwards from the small house',paper:'#e4cbb8',h:[[39,20,1,9,1,1,1],[64,24,2,10,2,1,2],[94,21,3,10,2,1,2]]},
  {n:'Industrial Yard',tip:'Separate the two structures',paper:'#d1c9c1',h:[[39,24,3,10,2,1,3],[70,44,2,12,2,1,6]]},
  {n:'Pier Crossing',tip:'Break the central bridge pier',paper:'#d3c9b9',h:[[40,20,2,10,2,1,1],[94,20,2,10,2,1,1]],extra:[[59,39,36,2,1],[75,41,3,19,3]]},
  {n:'Furnace Row',tip:'Bank over the steel furnace',paper:'#d1ae98',h:[[49,25,3,10,2,1,3],[89,25,2,11,2,1,6]],extra:[[78,43,4,17,6],[77,41,6,2,7]]},
  {n:'Sand Quarry',tip:'Shift the sand and hit the tower',paper:'#e1c69d',h:[[45,26,1,12,2,1,1],[86,26,3,10,2,1,2]],sand:[73,10,5]},
  {n:'Signal Station',tip:'Lob over the signal barrier',paper:'#c9d8c3',h:[[43,24,3,9,1,1,2],[84,28,3,10,2,1,3]],extra:[[72,47,4,13,6],[71,45,6,2,7]]},
  {n:'Skyline Court',tip:'Topple the rising skyline',paper:'#c3cedd',h:[[40,20,1,11,1,1,1],[63,23,3,9,2,1,2],[90,26,4,10,2,1,3]]},
  {n:'Breakwater Works',tip:'Clear the stepped embankment',paper:'#ccd2cb',h:[[49,22,2,10,2,1,3],[83,30,3,10,2,1,2]],extra:[[71,55,11,5,3],[75,51,7,4,1]]}
];
const CONTRACT_MODES=[
  {n:'Open',men:8,tip:''},
  {n:'Bank',men:5,tip:'Use the rubber bank; five shots'},
  {n:'Chain',men:6,tip:'Trigger the red support charges'},
  {n:'Guard',men:9,tip:'Break the shell; guards fight back'}
];
