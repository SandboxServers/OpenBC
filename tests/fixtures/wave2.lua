-- Exercise Lua startup and event dispatch through the real loader.
assert(_VERSION == "Lua 5.4")
assert(os == nil and io == nil and package == nil and debug == nil)
function mark_loss(ctx)
    if ctx.event_name == "ship_killed" then ctx.suppress_relay = true end
end

function mute(ctx)
    if ctx.event_name == "chat" and ctx.sender_slot == 1 then
        ctx.suppress_relay = true
    end
end
