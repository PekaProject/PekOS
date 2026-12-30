-- Boot through the BIOS with the real file and process calls.
local lab=require("computer.host.peka")
local hardware=require("machine.hardware")
local Disk=require("machine.sectors")
local bus=require("machine.bus")
local pointer=require("machine.pointer")
local screen=require("machine.console")
local installer=require("system.tests.installer")
local function read(path)
    local f=assert(io.open(path,"rb"))
    local data=f:read("*a")
    f:close()
    return data
end
local function disk(base,n,readonly)
    return assert(Disk.memory(base or "",n,readonly))
end
local function remount(d)
    if not d then return end
    local store=d.store
    store.fresh=d.generation<0
    return assert(Disk.open(store,d.sectors))
end
local function dump(d,path)
    local f=assert(io.open(path,"wb"))
    local limit=Disk.limit
    for i=0,d.sectors-1,limit do
        local data=assert(d:transfer(i,math.min(limit,d.sectors-i)))
        if data:find("[^%z]") then
            assert(f:seek("set",i*512))
            assert(f:write(data))
        end
    end
    assert(f:close())
end

local base="build/dev/"
local config=assert(hardware.configure({"d2_m1","d2_cpu100","d2_ram16",false,"d2_video","d2_fm","d2_hd32","d2_fdd"}))
local pool=lab.pool.new(lab.vm.prepare(read("build/programs/bios.d2")))
local now=0
local hd,fd
local pc,played,seen
local function boot(floppy)
    if pc then hd,fd=remount(hd),remount(fd) end
    pool:clear()
    pc=pool:acquire("development")
    pc.hardware=config
    pc.rtc=function() return 32400 end
    pc.sound=require("machine.sound").new({
        stream=function(rate,samples)
            if played and rate>0 and samples:find("[^%z]") then played=played+1 end
            return 1,function() end
        end,
        stop=function() end
    })
    pc:startClock(function() return now end)
    pc.bus=bus.new(pc,config,hd,fd)
    pc.bios={pool=pool,loader=lab.vm.loader,settings=floppy and 2 or 3}
end
local function run(command,typing,allow_sleep,interrupt)
    local t,cycles,progress=os.clock(),0,0
    now=now+0.02
    if command then pc:input(typing and command or command.."\r") end
    for turn=1,300000 do
        local status,n,info=pc:run(131072)
        now=now+n/100000000
        cycles=cycles+n
        if cycles-progress>50000000 then
            progress=cycles
            print("D2_BUILD",cycles,screen(pc):match("([^\n]*%S)%s*$") or "...")
            io.flush()
        end
        if interrupt and cycles>=interrupt then
            pc:input(3)
            interrupt=nil
        end
        if status=="frame" and allow_sleep and installer(pc) then return end
        if status=="sleep" then
            now=now+info+0.01
            if not pc.bios and pc.textMode and pc.card and pc.card[0] then
                local busy=false
                for _,job in pairs(pc.system.slots) do
                    if job.rights~=0 and job.wake then busy=true end
                end
                if not busy or allow_sleep then
                    local action=not command and "BIOS" or typing and "ввод" or command
                    print(("D2_DEV  %s  %d  %.3f"):format(action,cycles,os.clock()-t))
                    io.flush()
                    return
                end
            end
        elseif status=="frame" and seen and pc.width==320 and pc.height==200 and pc.frame then
            local pixel=(149*320+20)*4+1
            if pc.frame:sub(pixel,pixel+2)==string.char(250,174,80) then seen=seen+1 end
        elseif status~="budget" and status~="frame" then
            error(status.." "..tostring(info).."\n"..pc.serial.."\n"..screen(pc))
        end
    end
    error("Истёк бюджет команды "..tostring(command).."\n"..screen(pc))
end
local left,right,up,down=0x110000,0x110001,0x110002,0x110003
local home,lineEnd,delete=0x110004,0x110005,0x110006
local f2,f4,f5=0x11000a,0x11000c,0x11000d
local f7,f9,f10=0x11000f,0x110011,0x110012

local function desktop(key,name,ready)
    local before,until_time=pc.frames,now+4
    if key then pc:input(key) end
    local last=now
    repeat
        local state,n,delay=pc:run(65536)
        now=now+n/100000000
        if state=="sleep" then
            now=now+delay+0.001
        else
            assert(state=="frame" or state=="budget",state)
            if state=="frame" then last=now end
        end
    -- The application needs two desktop polls after the last frame to reply.
    until (state=="sleep" and pc.frames~=before and pc.inputMode==11 and now-last>=.12
           and (not ready or ready())) or now>=until_time
    assert(pc.inputMode==11 and pc.width>=640 and pc.frame and pc.frames~=before,screen(pc))
    if name then
        local f=assert(io.open(base..name..".rgba","wb"))
        f:write(pc.frame)
        f:close()
        print("D2_DEV",name,pc.width,pc.height)
    end
end
local function check(want)
    local text=screen(pc)
    assert(text:find(want,1,true),"Нет текста "..want.."\n"..text)
end

local function area(x,y,w,h)
    local rows={}
    for row=y,y+h-1 do
        local p=(row*pc.width+x)*4
        rows[#rows+1]=pc.frame:sub(p+1,p+4*w)
    end
    return table.concat(rows)
end

local function click(x,y)
    pointer.push(pc,x,y,1,0)
    pointer.push(pc,x,y,0,0)
    desktop()
end

local function pane() return area(175,277,255,50) end
local function hint() return area(25,118,584,19) end

local function newProject(y,answer)
    local tree=area(24,90,80,70)
    click(206,52)
    click(225,y)
    -- The dialog can close before the IDE has finished creating the project.
    local function created() return tree~=area(24,90,80,70) end
    desktop(answer,nil,created)
    assert(created(),"Дерево проекта не обновилось")
end

local function assembly()
    desktop("apps/dev/code.d2\r")
    newProject(158,"C:/home/documents/d2ir\r")
    desktop(down)
    desktop(down)
    desktop(lineEnd)
    desktop(13)
    desktop("ic")
    desktop(9)
    desktop(" r9, 0")
    desktop(f7)
    local errors=pane()
    desktop("r2")
    desktop(f7)
    assert(errors~=pane(),"ASM не пересобрал программу после исправления")
    desktop(down)
    desktop(f9)
    desktop(3)
    click(380,52)
    desktop("CALL")
    desktop(lineEnd)
    desktop(" ; ")
    desktop(22)
    desktop(f7)
    desktop(20)
    local blank=hint()
    desktop("icons")
    assert(blank==hint(),"В подсказках C появилась команда iconst из ASM")
end

local function project()
    local function listing() return area(214,99,282,153) end
    desktop("apps/dev/code.d2\r")
    desktop(16)
    desktop(down)
    desktop(down)
    desktop(13)
    newProject(95,13)
    local main=listing()
    desktop(20)
    desktop("desk_beg")
    desktop(9)
    desktop("(")
    local first=hint()
    desktop("&v,")
    assert(first~=hint(),"Не сменился аргумент подсказки SDK")
    desktop(1)
    desktop("int main(void) {")
    desktop(13)
    desktop("return 0;")
    desktop(19)
    desktop("sample.c\r")
    desktop(23)
    assert(main==listing(),"При закрытии вкладки изменился исходник")
    desktop(f7)
    desktop(f9)
    local entry=listing()
    desktop(down)
    desktop(down)
    local pc3=listing()
    desktop(13)
    assert(pc3~=listing(),"Не открылись байты команды")
    desktop(13)
    assert(pc3==listing(),"Потерян адрес при возврате из HEX")
    desktop(6)
    desktop("sum\r")
    assert(entry~=listing(),"Не найдена функция из карты сборки")
    click(380,52)
    assert(main~=listing(),"Не открыт второй модуль")
    desktop(home)
    desktop("X")
    desktop(f7)
    local errors=pane()
    desktop(26)
    desktop(f7)
    assert(errors~=pane(),"После исправления не обновился вывод сборки")
    desktop(f9)
    desktop(home)
    local sum=listing()
    desktop(6)
    desktop("main\r")
    assert(entry==listing() and sum~=entry,"Переход между функциями D2IR не сработал")
    desktop(8)
    assert(sum==listing(),"Не восстановлена функция из истории")
    desktop(27)
    desktop(21)
    desktop(6)
    desktop("sum(2,3)\r")
    desktop(left)
    -- An argument hint can cover the line below the call.
    local function invocation() return area(214,167,300,17) end
    local call=invocation()
    desktop(10)
    assert(call~=invocation(),"Не найдено определение sum")
    desktop(21)
    assert(call==invocation(),"Не восстановлено место вызова sum")
    click(156,52)
    click(194,137)
    desktop("sum(2,3)\r")
    local matches=pane()
    click(198,285)
    assert(matches~=pane() and call~=invocation(),"Не открыт результат поиска по проекту")
    desktop(15)
    desktop("Makefile\r")
    desktop(down)
    desktop(right)
    desktop(" ")
    desktop(19)
end

local function gotoFolder(path)
    desktop(12)
    desktop(path.."\r")
end

local function copyFolder(source,destination)
    desktop("desk\r")
    desktop(f10)
    desktop(13)
    gotoFolder(source)
    desktop(6)
    desktop("mayak\r")
    desktop(home)
    desktop(3)
    gotoFolder(destination)
    desktop(22)
end

local function consoleBoot()
    boot()
    pc:keyboard(256)
    run()
    pc:keyboard(0)
    check("C:/>")
end

local function install()
    hd=disk("",config.hdd)
    boot(true)
    run(nil,true,true)
    assert(installer(pc)=="choose")
    run(13,true,true)
    assert(installer(pc)=="format")
    run("y",true,true)
    assert(installer(pc)=="done")
    fd=nil
    consoleBoot()
    assert(pc.bus.source.kind==5)
end
if arg[1]=="blank" then
    fd=disk(read(base..arg[2]),32768,true)
    install()
else
    hd=disk(read(base..assert(arg[1],"Укажите образ HDD")),config.hdd)
    if arg[2] then fd=disk(arg[2]=="blank" and "" or read(base..arg[2]),arg[2]=="blank" and 2880 or 32768) end
    consoleBoot()
end
for line in io.lines() do
    if line:sub(1,1)=="?" then check(line:sub(2))
    elseif line=="@ok" then
        local text=screen(pc)
        for _,error in ipairs({"Код завершения","Ошибка","Неизвестная","Не найдено   ",
                               "Выполнение прервано","Программа остановлена"}) do
            assert(not text:find(error,1,true),text)
        end
    elseif line:sub(1,8)=="@insert " then
        local name,content=line:match("^@insert (%S+) (.+)$")
        run("edit "..name,false,true)
        check("Pek Edit")
        run(content.."\r",true,true)
        run(f2,true,true)
        run(27,true)
    elseif line=="@edit" then
        local function key(k) run(k,true,true) end
        run("edit check.c",false,true)
        check("Pek Edit")
        key("#include <stdio.h>\rint main(void) {\r    puts(name);\r    return 0;\r}")
        key(f7)
        check("Не объявлено имя name")
        check("Стр     3")
        key('    char *name="EDITOR OK";\r')
        key(f5)
        check("EDITOR OK")
        check("для возврата")
        key(13)
        check("Программа завершена")
        key(27)
        run("check.d2")
        check("EDITOR OK")
        run("edit loop.c",false,true)
        key("int main(void){for(;;){}}")
        run(f5,true,true,5000000)
        check("Выполнение прервано")
        key(27)
        check("C:/>")
        run("type loop.c")
        check("for(;;)")
        run("edit check.lua",false,true)
        key("local n = 6\r!print(n * 7)")
        key(f7)
        check("Стр     2")
        key(delete)
        key(f5)
        check("42")
        check("для возврата")
        key(13)
        key(27)
        check("C:/>")
    elseif line=="@desk" then
        desktop("apps/dev/code.d2 EX/HELLO.C\r","source")
        local function firstLines() return area(214,99,260,34) end
        local source=firstLines()
        desktop(11)
        assert(source~=firstLines(),"Строка не закомментирована")
        desktop(11)
        desktop(home)
        assert(source==firstLines(),"Повторное комментирование изменило исходник")
        desktop(down)
        local empty=firstLines()
        desktop(11)
        assert(empty~=firstLines(),"В пустой строке не появился комментарий")
        desktop(11)
        assert(empty==firstLines(),"Вместо пустой строки остался комментарий")
        desktop(up)
        desktop(4)
        assert(source~=firstLines(),"Строка не продублирована")
        desktop(26)
        desktop("X")
        local status=area(175,277,255,16)
        local first=firstLines()
        desktop(f7,"error")
        assert(status~=area(175,277,255,16) and first~=firstLines(),
            "Код не показал причину ошибки и строку")
        desktop(26)
        desktop(f5,"output")
    elseif line=="@assembly" then assembly()
    elseif line=="@ide" then project()
    elseif line=="@notes" then
        seen,played=0,0
        run("notes")
        assert(played==8 and seen>0,"FM "..played.."  изображение "..seen.."\n"..screen(pc))
        played,seen=nil,nil
    elseif line=="@window" then
        desktop("counter\r","window")
        local function counter() return area(230,159,180,30) end
        local before=counter()
        desktop(32,"clicked")
        local after=counter()
        assert(after~=before,"Окно не обработало пробел")
        desktop(32)
        assert(counter()~=after,"Значение счётчика не изменилось")
        consoleBoot()
        desktop("counter.lua\r")
        assert(counter()==before,"Окна до и после сборки Lua различаются")
        desktop(32)
        assert(counter()==after,"После сборки Lua отличается реакция на ввод")
        consoleBoot()
        run("edit ex/window.c",false,true)
        check("Pek Edit")
        desktop(f5)
        assert(counter()==before,"Окна C и Lua различаются при открытии")
        desktop(32)
        assert(counter()==after,"Окна C и Lua различаются после ввода")
    elseif line=="@restart" then
        consoleBoot()
    elseif line=="@session" then
        run("echo C:/ex/menu.d2 > autoexec.bat")
        boot()
        run(nil,true,true)
        check("В консоль")
        desktop("1\r")
        assert(pc.system.slots[5],"Из своей оболочки не открылось окно Гайда")
        desktop(f10)
        desktop(up)
        desktop(up)
        run(13,true,true)
        check("Выбор")
        run("0")
        check("C:/>")
        consoleBoot()
        check("AUTOEXEC.BAT пропущен")
    elseif line=="@bare" then
        boot(true)
        run(nil,true,true)
        check("Моё ядро")
        assert(not next(pc.system.slots),"Пример запущен под управлением PekOS")
        run("Мир",true,true)
        check("Мир")
        fd=nil
        consoleBoot()
    elseif line=="@exportapp" then
        -- Use the binary from @window with a user-supplied manifest and shortcut.
        run("mkdir c:/temp/mayak")
        run("copy c:/ex/window.d2 c:/temp/mayak/mayak.d2")
        run("cd c:/ex")
        run("cc icon.c -o icon.d2")
        run("icon")
        check("Готово   mayak.bmp")
        desktop("desk\r")
        desktop(f10)
        desktop(13)
        gotoFolder("C:/temp/mayak")
        desktop(home)
        desktop(16)
        desktop("Маяк")
        desktop(9)
        desktop("C:/ex/mayak.bmp")
        desktop(9,"properties")
        desktop(9)
        desktop(13) -- One action creates both the shortcut and its portable icon.
        consoleBoot()
        run("type home/desktop/mayak.lnk")
        check("mayak.d2")
        copyFolder("C:/temp","A:/")
    elseif line=="@receiveapp" then
        run("install a:/series.pek",false,true)
        check("Без подписи")
        run("y",true)
        check("Установка завершена")
        run("apps/series/series.lua 20")
        check("1 + ... + 20 = 210")
        run("install a:/hello.pek",false,true)
        check("Без подписи")
        run("y",true)
        check("Установка завершена")
        run("apps/start/start")
        check("Привет из PekOS!")
        copyFolder("A:/","C:/apps")
        pc.bus:replace(nil)
        fd=nil
        desktop(f10)
        for i=1,4 do desktop(down) end
        desktop(13)
        desktop("м","programs")
        assert(area(192,90,387,200):find("\204\051\000",1,true),"Значок не перенесён с программой")
        desktop(13)
        local before=area(230,159,180,30)
        desktop(32)
        assert(before~=area(230,159,180,30),"Программа из папки не запустилась без дискеты")
        consoleBoot()
        run("type apps/mayak/package.app")
        check("entry=mayak.d2")
        check("title=Маяк")
        check("icon=icon.bmp")
    elseif line=="@reboot" then install()
    elseif line=="@transfer" then
        local program=remount(fd)
        fd=disk(read(base.."../os-boot.img"),32768,true)
        install()
        fd=program
        pc.bus:replace(fd)
    elseif line=="@setup" then
        run("cls")
        run("a:/setup",false,true)
        check("Peka Dev")
        check("Y / Esc")
        run("y",true)
        check("Установка завершена")
    elseif line=="@blank" or line=="@blank16" then
        fd=disk("",line=="@blank" and 2880 or 32768)
        pc.bus:replace(fd)
    elseif line=="@eject" then
        pc.bus:replace(nil)
        fd=nil
    elseif line=="@desktop" then
        desktop("desk\r","desktop")
        desktop(f10)
        desktop(down)
        desktop(13)
        desktop("ver\r","version")
        -- These packages use the guest CC too. Check resource access after installation.
        desktop(23)
        desktop(5)
        gotoFolder("C:/apps/guide/guide.d2")
        assert(pc.system.slots[4],"Гайд не запустился в собранной системе")
        desktop(13)
        assert(pc.system.slots[5],"Из первой статьи не открылась галерея")
        desktop(f4)
        assert(pc.system.slots[6],"Исходник примера не открылся без Dev")
    elseif line:sub(1,8)=="@insert:" then
        fd=disk(read(base..line:sub(9)),32768,true)
        pc.bus:replace(fd)
    elseif line:sub(1,7)=="@write " then
        run("format a: /image "..line:sub(8),false,true)
        check("Удалить все данные")
        run("y",true)
        check("Образ записан")
    elseif line:sub(1,9)=="@protect " then
        local generation=fd.generation
        run("format a: /image "..line:sub(10),false,true)
        check("Удалить все данные")
        run(27,true)
        assert(fd.generation==generation,"Отмена изменила дискету")
        run("format a: /image "..line:sub(10),false,true)
        run("y",true)
        check("Неверное имя или формат")
        assert(fd.generation==generation,"Ошибочный образ затронул дискету")
    elseif line:sub(1,6)=="@save " then dump(hd,base..line:sub(7))
    elseif #line>0 then run(line) end
end
pool:clear()
assert(pool.bytes==0)
