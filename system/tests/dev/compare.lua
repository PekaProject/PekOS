-- Give the guest CC and external d2cc identical key input and memory limits.
local lab=require("computer.host.peka")
local codec=require("vm.codec")
local float=require("vm.float")
local listing=assert(io.open(arg[1].."/decoded.txt","r"))
local instructions=0
local assembled={}

local function check(name,bytes)
    for id,func in ipairs(codec.decode(bytes)) do
        for pc,ins in ipairs(func.code) do
            if name=="instructions" then assembled[ins[1]]=true end
            local row={id,pc,ins[1]}
            if ins[1]=="dconst" then
                -- Compare IEEE 754 words, avoiding locale and rounding differences.
                row[4]=ins[2]
                row[5],row[6]=float.split(ins[3])
            else
                for i=2,#ins do row[#row+1]=ins[i] end
            end
            local want=table.concat(row," ")
            local got=listing:read("*l")
            assert(got==want,("%s, D2IR %s, получено %s"):format(name,want,tostring(got)))
            instructions=instructions+1
        end
    end
end

local function run(name,expected)
    local f=assert(io.open(arg[1].."/"..name..".d2","rb"))
    local bytes=f:read("*a")
    f:close()
    check(name,bytes)
    local image=lab.vm.prepare(bytes,"auto")
    local steps=0
    for i,want in ipairs(expected) do
        local pc=lab.computer.new(image)
        pc:buttons(i-1)
        local cpu=pc.cpu
        local stack=cpu:read(4,4)
        repeat
            local state=pc:run(65536)
            if state~="budget" then break end
        until cpu.steps>=3000000
        assert(cpu.status=="halt" and cpu.value==want,
            ("%s, вход %d, ожидалось %d, получено %s %s"):format(name,i-1,want,cpu.status,tostring(cpu.value)))
        assert(cpu:read(4,4)==stack,name.." не восстановил стек")
        steps=steps+cpu.steps
    end
    return steps,#bytes
end

print("Программа       Бюджет CC / d2cc    Байты CC / d2cc")
local count=0
for line in io.lines() do
    local name,values=line:match("^(%S+) (.+)$")
    local expected={}
    for s in values:gmatch("%S+") do expected[#expected+1]=assert(tonumber(s)) end
    assert(#expected==8)
    local a,n=run("cc-"..name,expected)
    local b,m=run("llvm-"..name,expected)
    print(("%-13s %9d / %-9d %6d / %d"):format(name,a,b,n,m))
    count=count+#expected
end
assert(count>0)
run("instructions",{42})
local ops=0
for name in pairs(require("vm.isa").schema) do
    assert(assembled[name],"ASM не проверяет команду "..name)
    ops=ops+1
end
print("Ассемблер, проверено команд D2IR",ops)
assert(listing:read("*l")==nil,"В листинге есть лишние команды")
listing:close()
print("Дизассемблер и VM, совпали команды и операнды",instructions)
print("Совпали результаты и состояние стека, входов на компилятор",count)
