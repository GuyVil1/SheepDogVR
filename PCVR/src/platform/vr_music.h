#pragma once
void Music_MarkBuffer(bool mark);
bool Music_Available();
int Music_Forced();
void Music_Update(int clip,bool wheel,bool prompt);
double Music_TitleSeconds();
bool Music_Test();
bool Music_LiveTest();
