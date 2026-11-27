#include "util.h"
#include <iostream>
using namespace std;
int clampInt (int val,int minval, int maxval){
if(val<minval){
return minval;
}
if(val>maxval){
return maxval;
}
return val;
}

void trimWhitespace(char* str){
if(str == nullptr){
return ;
}
int start=0;
while(str[start]==' ' || str[start] =='\t'|| str[start]=='\r' || str[start]=='\n'){
++start;
}
int len=0;
while(str[start+len] !='\0'){
str[len]=str[start+len];
++len;
}
str[len] ='\0';
while(len>0 && (str[len-1] ==' ' || str[len-1]=='\t' || str[len-1]=='\r' || str[len-1]=='\n')){
str[len-1]='\0';
--len;
}
}
bool stringEquals(const char*a, const char*b){
if((a==nullptr || b==nullptr)){
return false;
}
int i=0;
while((a[i]!='\0' && b[i]!='\0')){
if(a[i]!=b[i]){
return false;
}
++i;
}
return a[i]==b[i];
}
void printHeader(const char* title){
cout<<"  "<<(title?title: "")<<"\n";
}
void clearScreen(){
cout<<"\n";
}


