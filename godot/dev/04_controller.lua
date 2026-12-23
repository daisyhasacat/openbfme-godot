-- OpenBFME entry point corresponding to BFME2Lua/dev/controller.lua.
-- Engine actions stay in the Godot host; bindings and UI state reload in Lua.
controller={
    config=require('lib.controller.config'),
    controls=require('lib.controller.controls'),
    ui=require('lib.controller.palantir'),
}
-- context: menu, game, ring or placement (controller_input.gd context())
function controller.action(button, context)
    return controller.controls.action(button,context)
end
