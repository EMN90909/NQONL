-module(nqonl).
-export([main/0]).
main() ->
    Parts = string:tokens("name=demo version=1.0 private=true", " "),
    case lists:all(fun(P) -> string:chr(P, $=) > 1 end, Parts) of
        true -> io:format("ERLANG_NQONL_OK~n"), halt(0);
        false -> halt(1)
    end.
