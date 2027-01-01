for _, name in ipairs({
    "io", "os", "debug", "package", "require", "load", "loadfile", "dofile",
    "pcall", "xpcall", "getmetatable", "setmetatable", "collectgarbage",
    "print", "warn",
}) do
    assert(rawget(_G, name) == nil, name)
end

for _, name in ipairs({ "create", "resume", "wrap", "yield", "close" }) do
    assert(rawget(coroutine, name) == nil, name)
end

assert(string.upper("lua") == "LUA")
assert(table.concat({ "L", "ua" }) == "Lua")
assert(math.abs(-1) == 1)
assert(utf8.len("Lua") == 3)
local thread, main = coroutine.running()
assert(main and coroutine.status(thread) == "running")
assert(not coroutine.isyieldable())

counter = 0

function handle(ctx)
    assert(ctx.event_name == "demo" and ctx.sender_slot == -1)
    assert(ctx.cancelled == false and ctx.suppress_relay == false)
    assert(ctx.event_data == nil)
    counter = counter + 1
    if counter == 1 then
        ctx.cancelled = true
        ctx.suppress_relay = true
    else
        ctx.cancelled = "true"
        ctx.suppress_relay = 1
    end
end

function clear(ctx)
    assert(ctx.cancelled == true and ctx.suppress_relay == true)
    ctx.cancelled = false
    ctx.suppress_relay = false
end

function spin(ctx)
    ctx.cancelled = true
    while true do end
end

function memory(ctx)
    ctx.suppress_relay = true
    local blocks = {}
    for i = 1, 20 do
        blocks[i] = string.rep(string.char(i), 1024 * 1024)
    end
end

function fail(ctx)
    ctx.cancelled = true
    ctx.suppress_relay = true
    error("handler failed")
end
