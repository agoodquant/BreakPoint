// Only a small fraction of the court light reaches the back of the
// mouth. The first channel is sampled from the two animated lip edges.
float through=saturate(Exposure.x);
float direct=through*(.225+.276*saturate(Gap));
float bounce=.011+.035*saturate(Gap);
float enamel=saturate(Pigment.b*4.-Pigment.r*.34);
float3 shade=float3(1.01,.962,.97)+enamel*float3(-.039,.084,.206);
return Pigment.rgb*shade*(bounce+direct);
