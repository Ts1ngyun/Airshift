// Smoke_01_HD, SmokeOut. Centimetres converted to metres. The 1.18
// Vapor gain and sRGB transfer are compensated in the packed colour.
namespace dust936 {
constexpr unsigned count=20;
constexpr RGB tint=0x928e8c;
constexpr double delay=0.0500000007;
constexpr double radius=0.52;
constexpr double elevation=0.5;
constexpr double cylinderHeight=0.01;
constexpr double accel=2;
constexpr double lifeMin=1;
constexpr double lifeMax=2;
constexpr double dragMin=2;
constexpr double dragMax=6;
constexpr double speedMin=50;
constexpr double speedMax=66;
constexpr double riseMin=1.5;
constexpr double riseMax=5;
constexpr double turnMin=-0.0250000004;
constexpr double turnMax=0.0250000004;
constexpr double widthMin=6.66;
constexpr double widthMax=10;
constexpr double frameCurve[]={
    0.100000001,4.23750734,8.23595905,12.0952044,15.815094,19.3954754,22.8361988,26.1371174,
    29.2980766,32.3189278,35.1995125,37.9391556,40.5379639,42.9960632,45.3132935,47.489521,
    49.5245781,51.4183159,53.1706009,54.7812691,56.2501602,57.57687,58.7609787,59.8028526,
    60.7023659,61.4593582,62.0736885,62.5451851,62.8737259,63.0591431,63.1012764,63,
};
constexpr double alphaCurve[]={
    0,0.209677413,0.419354796,0.623374343,0.599193513,0.542741954,0.486290365,0.429838777,
    0.373387128,0.31693548,0.290322602,0.276497722,0.262672842,0.248847947,0.235023066,0.221198171,
    0.207373291,0.193548426,0.179723501,0.165898606,0.152073771,0.138248891,0.124423973,0.110599086,
    0.096774213,0.0829493478,0.0691244081,0.055299513,0.0414746851,0.027649818,0.0138248941,0,
};
constexpr double sizeCurve[]={
    0.5,0.700000048,0.900000036,1.10000002,1.26111114,1.30555558,1.35000002,1.39444447,
    1.43888891,1.48333335,1.52777779,1.57222223,1.61666667,1.66111112,1.70555556,1.75,
};
} // namespace dust936
