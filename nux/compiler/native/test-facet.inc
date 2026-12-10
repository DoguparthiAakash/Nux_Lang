    auto move=[&](int x,int y){SendMessageW(win,WM_MOUSEMOVE,0,MAKELPARAM(x,y));};
    auto press=[&](){SendMessageW(win,WM_LBUTTONDOWN,0,0);render();};
    auto release=[&](){SendMessageW(win,WM_LBUTTONUP,0,0);render();};
    auto click=[&](int x,int y){move(x,y);press();release();};
    require(app.state[0]==1 && app.draws>300,"no solid geometry");
    auto center=[&](){return GetPixel(app.canvas,277,270);};
    auto tide=center();
    require(tide!=RGB(21,36,64),"empty center");
    // Capture the actual Win32 surface for the example preview.
    BITMAPINFO bmi{};
    auto &h=bmi.bmiHeader;
    h.biSize=sizeof h;h.biWidth=app.w;h.biHeight=-app.h;
    h.biPlanes=1;h.biBitCount=32;
    std::vector<DWORD> pixels(app.w*app.h);
    auto spareBitmap=CreateBitmap(1,1,1,1,nullptr);
    SelectObject(app.canvas,spareBitmap);
    require(GetDIBits(app.canvas,bitmap,0,app.h,pixels.data(),&bmi,DIB_RGB_COLORS)==app.h,"capture failed");
    SelectObject(app.canvas,bitmap);DeleteObject(spareBitmap);
    BITMAPFILEHEADER header{};
    header.bfType=0x4d42;header.bfOffBits=sizeof header+sizeof h;
    header.bfSize=header.bfOffBits+DWORD(pixels.size()*4);
    std::ofstream shot("out/facet.bmp",std::ios::binary);
    shot.write((char*)&header,sizeof header).write((char*)&h,sizeof h).write((char*)pixels.data(),pixels.size()*4);
    click(640,340);require(app.state[0]==1&&app.state[2]==1,"pause");
    click(720,130);require(app.state[3]==1&&center()!=tide,"material");
    click(720,235);require(app.state[4]==1&&app.draws<300,"wire");
    move(270,260);press();move(310,280);render();release();
    require(app.state[0]==41&&app.state[1]==20,"drag");
    click(650,400);require(app.state[0]==0&&app.state[1]==0,"reset");
    click(610,240);click(620,130);click(650,340);
    require(app.state[2]==0&&app.state[4]==0&&app.state[3]==0,"resume");
    for(int tilt : {-80,0,80}){
      app.state[1]=tilt;
      for(int i=0;i<360;++i){render();require(app.draws>300,"empty frame");}
    }
    DestroyWindow(win);
    std::cout<<"Facet controls and 1080 rendered frames passed\n";
    return;
