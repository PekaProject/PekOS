-- Feed recorded responses into M1 sockets. The guest still has to request access.
local Gateway=require("machine.gateway")

return function(clock,send)
    local bridge={gate=Gateway.new(),count=0}

    function bridge:request(nic,pid,op,param,data)
        local req=assert(Gateway.parse(op,param,data))
        assert(req.protocol=="HTTPS" and req.method=="GET")
        local s=assert(nic:socket(pid,"http"))
        s.remote,s.request=self,req
        self.count=self.count+1
        local approved,err=self.gate:authorize(s,req,clock())
        assert(approved~=nil,err)
        if approved then self:start(s) end
        return s.fd
    end

    function bridge:start(s)
        s.connecting=true
        send(s.request.url,function(reply)
            if not s.remote then return end
            s.connecting=nil
            s.status,s.body,s.headers,s.cursor=reply.status,reply.body,"",1
            s:wake()
        end)
    end

    function bridge:poll(s)
        if s.approval then return 8 end
        return s.connecting and 0 or 5
    end

    function bridge:read(s,len)
        local bytes=s.body:sub(s.cursor,s.cursor+len-1)
        s.cursor=s.cursor+#bytes
        return #bytes,bytes
    end

    function bridge:drop(s)
        self.gate:cancel(s)
        self.count=self.count-1
        s.remote=nil
    end

    return bridge
end
