"""Wake of the Ravager: the game's own wall pictures already are a kit. This table says, for the Tyr set, which columns of a narrow piece are the cap
(the rest is the painted slope of the side, which an upright wall does not need) and which plain faces go on the sides that no picture shows."""
CAP={}
def _(ids,a,b,f):
    for i in ids: CAP[i]=(a,b,f)
_((246,291,295,357,462,2401,2402,247),4,20,'red'); _((245,),3,19,'red'); _((249,),0,16,'red'); _((463,464,279,296),0,16,'red')
_((289,292,293,294,2399),5,18,'white'); _((2400,),6,19,'white'); _((288,290),4,20,'white'); _((276,),0,16,'white')
_((306,358,308),4,20,'grey'); _((309,312),0,16,'grey')
_((319,2406,2407,320,321,467),6,18,'tan'); _((343,345,350,351,352),6,17,'tan'); _((347,349,353,354,355),3,15,'tan'); _((344,),5,16,'tan'); _((348,),2,13,'tan'); _((2815,2816),0,11,'tan'); _((332,),0,16,'tan'); _((334,),0,17,'tan')
FACE={'red':(472,473,471,278),'white':(273,470,275),'grey':(297,298),'tan':(330,333,468)}
