/* Host-only original composition, pinned to Habitat Takes. No engine changes. */
const ENGINE='22f94368c6bfc47b38b566ce65214acaf65e7deae884629b242066220c761b01';
function suite(feedback,transpose=0){
 if(![0,100].includes(feedback)||![0,5].includes(transpose))throw Error('Unsupported suite variant');
 const events=[],at=(ms,op,a=0,b=0,c=0)=>events.push([ms*24,op,a,b,c]);
 at(0,5,1);at(0,4,feedback);at(0,7,205,170,45);at(0,8,0);at(0,7,65,24,180);at(0,8,1);at(0,9,0);at(0,13,256);
 const chords=[[43,55,62,69],[45,52,64,71],[46,53,60,72],[41,53,65,70],[48,55,63,74],[43,50,58,67]];
 for(let i=0;i<chords.length;i++){
  const start=400+i*4300;at(start,2,1);at(start,6,[32,96,128,64,112,128][i]);
  if(i===2)at(start,9,1);if(i===4)at(start,9,0);
  if(i===3)at(start,10,2,96);if(i===4)at(start,10,2,0);
  chords[i].forEach((n,j)=>{const t=start+j*183;at(t,0,n+transpose,112-j*8);at(t+280,1,n+transpose);});
  for(let j=0;j<9;j++){
   const t=start+850+j*300;const rise=j<=4?j:8-j;
   at(t,11,64+rise*48);at(t,12,i%2?256-rise*48:64+rise*48);
  }
  if(i%2===1){const n=chords[i][1]+12+transpose;at(start+2900,0,n,95);at(start+3100,1,n);}
  at(start+3650,2,0);
 }
 at(26900,11,0);at(27700,3);events.sort((a,b)=>a[0]-b[0]);
 return {schema:1,engine:ENGINE,sampleRate:24000,seed:42,preset:0,frames:27700*24,events};
}
module.exports={suite};
