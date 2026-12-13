using System;
using BreakPoint;
using System.IO;
class Balance
{
 static void Main(){
  var players=File.ReadAllLines("Unity/Assets/Resources/Ratings.txt");
  for(int k=0;k<4;k++)
  for(int aim=0;aim<2;aim++){
   int own=0,other=0,won=0,longest=0,shots=0;
   for(int i=0;i<16;i++){
    var a=Rally.Player.Parse(players[i]);var b=Rally.Player.Parse(players[15-i]);
    var game=new Rally(a,b){Difficulty=k};
    int hits=0;
    for(int j=0;j<180000&&!game.Over;j++){
     float angle=game.Hits%4<2?1:-1;
     game.Step(1f/120,angle*aim,0,true,Rally.Stroke.Drive);
     if(game.Hits>hits)shots++;
     hits=game.Hits;
    }
    if(!game.Over){Console.WriteLine("Stuck");break;}
    own+=game.Score[0];other+=game.Score[1];if(game.Score[0]>game.Score[1])won++;
    longest=Math.Max(longest,game.Best);
   }
   Console.WriteLine("Level {0} {1}: wins {2}/16, points {3}-{4}, mean {5:0.0}, longest {6}",k,aim==0?"middle":"corners",won,own,other,shots/(double)(own+other),longest);
  }
 }
}
