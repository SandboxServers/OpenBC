port module Courier exposing (main)

{-| The Courier: the state of things as a newspaper. Every sentence is made here, from the
numbers and from what the sessions wrote themselves. Nothing is made up to fill a column.
-}

import Browser
import Html exposing (..)
import Html.Attributes as A exposing (attribute, class, style)
import Json.Decode as D exposing (Decoder)
import Svg
import Svg.Attributes as S


port news : (D.Value -> msg) -> Sub msg


type alias Notice =
    { kind : String, title : String, detail : String, since : Float, open : String, slow : Bool }


type alias Session =
    { key : String, name : String, state : String, says : String, recent : Int, flying : Int, last : Float, waits : List Wait }


type alias Wait =
    { on : String, what : String }


type alias Flight =
    { key : String, scene : String, original : Bool, who : String, machine : String, elapsed : Float, typical : Float, over : Bool }


type alias Landed =
    { scene : String, bad : Bool, end : Float }


type alias Stage =
    { title : String, checks : Int, closed : Int }


type alias Paper =
    { now : Float
    , date : String
    , time : String
    , alarms : List Notice
    , sessions : List Session
    , fly : List Flight
    , waiting : Int
    , landed : List Landed
    , hours : List ( Int, Int )
    , closed : Maybe Int
    , checks : Maybe Int
    , stages : List Stage
    , merged : List String
    , pulls : List String
    , cpu : Maybe Float
    , signed : Bool
    , solved : List String
    , war : List String
    }


and : Decoder a -> Decoder (a -> b) -> Decoder b
and =
    D.map2 (|>)


paper : Decoder Paper
paper =
    D.succeed Paper
        |> and (D.field "now" D.float)
        |> and (D.field "date" D.string)
        |> and (D.field "time" D.string)
        |> and (D.field "alarms" (D.list (D.map6 Notice (D.field "kind" D.string) (D.field "title" D.string) (D.field "detail" D.string) (D.field "since" D.float) (D.field "sheet" D.string) (D.field "key" D.string |> D.map (String.startsWith "stuck:")))))
        |> and (D.field "sessions" (D.list (D.map8 Session (D.field "key" D.string) (D.field "name" D.string) (D.field "state" D.string) (D.field "says" D.string) (D.field "recent" D.int) (D.field "flying" D.int) (D.field "last" D.float) (D.field "waits" (D.list (D.map2 Wait (D.oneOf [ D.field "on" D.string, D.succeed "" ]) (D.oneOf [ D.field "what" D.string, D.succeed "" ])))))))
        |> and (D.field "fly" (D.list (D.map8 Flight (D.field "key" D.string) (D.field "scene" D.string) (D.field "original" D.bool) (D.field "who" D.string) (D.field "machine" D.string) (D.field "elapsed" D.float) (D.field "typical" D.float) (D.field "over" D.bool))))
        |> and (D.field "waiting" (D.list D.value) |> D.map List.length)
        |> and (D.field "recent" (D.list (D.map3 Landed (D.field "scene" D.string) (D.field "bad" D.bool) (D.field "end" D.float))))
        |> and (D.field "hours" (D.list (D.map2 Tuple.pair (D.index 0 D.int) (D.index 1 D.int))))
        |> and (D.field "closed" (D.nullable D.int))
        |> and (D.field "checks" (D.nullable D.int))
        |> and (D.field "milestones" (D.list (D.map3 Stage (D.field "title" D.string) (D.field "checks" D.int) (D.field "closed" D.int))))
        |> and (D.field "merged" (D.list (D.field "title" D.string)))
        |> and (D.field "pulls" (D.list (D.field "title" D.string)))
        |> and (D.maybe (D.at [ "host", "cpu" ] D.float))
        |> and (D.field "signed" D.bool)
        |> and (D.oneOf [ D.at [ "away", "over" ] (D.list D.string), D.succeed [] ])
        |> and (D.field "war" (D.list D.string))


main : Program () (Maybe Paper) (Maybe Paper)
main =
    Browser.element
        { init = \_ -> ( Nothing, Cmd.none )
        , update = \new old -> ( if new == Nothing then old else new, Cmd.none )
        , subscriptions = \_ -> news (D.decodeValue paper >> Result.toMaybe)
        , view = \m -> m |> Maybe.map view |> Maybe.withDefault (p [ class "wait" ] [ text "The presses are being inked." ])
        }



-- WORDS


count : Int -> String
count n =
    [ "no", "one", "two", "three", "four", "five", "six", "seven", "eight", "nine", "ten", "eleven", "twelve" ]
        |> List.drop n
        |> List.head
        |> Maybe.withDefault (thousands n)


thousands : Int -> String
thousands n =
    if n < 1000 then
        String.fromInt n

    else
        thousands (n // 1000) ++ "," ++ String.padLeft 3 '0' (String.fromInt (modBy 1000 n))


things : Int -> String -> String
things n what =
    count n ++ " " ++ what ++ (if n == 1 then "" else "s")


span_ : Float -> String
span_ s =
    if s < 90 then
        things (round s) "second"

    else if s < 5400 then
        things (round (s / 60)) "minute"

    else
        things (round (s / 3600)) "hour"


cap : String -> String
cap s =
    String.toUpper (String.left 1 s) ++ String.dropLeft 1 s


sentence : String -> String
sentence s =
    let
        t =
            String.trim s
    in
    if t == "" || List.any (\e -> String.endsWith e t) [ ".", "!", "?", "…" ] then
        cap t

    else
        cap t ++ "."


clip : Int -> String -> String
clip n s =
    if String.length s <= n then
        s

    else
        String.left n s |> String.words |> List.reverse |> List.drop 1 |> List.reverse |> String.join " " |> (\x -> x ++ " …")


opens : String -> List (Attribute msg)
opens key =
    [ attribute "data-open" key, attribute "data-f" ("o:" ++ key), attribute "tabindex" "0", attribute "role" "button" ]



-- THE LEAD


type alias Lead =
    { head : String, deck : String, open : String, first : String }


lead : Paper -> Lead
lead d =
    let
        you =
            List.filter (.kind >> (==) "you") d.alarms

        broken =
            List.filter (.kind >> (==) "broken") d.alarms

        slow =
            List.filter .slow broken

        oldest =
            slow |> List.map .since |> List.minimum |> Maybe.withDefault d.now

        done =
            Maybe.map2 (\c n -> toFloat c / toFloat (max 1 n)) d.closed d.checks |> Maybe.withDefault 0
    in
    case ( you, List.filter (not << .slow) broken ) of
        ( a :: more, _ ) ->
            { head = "A Decision Is Awaited"
            , deck = a.title
            , open = a.open
            , first = "The work has come to a question that only its owner can answer. " ++ sentence a.title
                ++ (if List.isEmpty more then "" else " " ++ cap (count (List.length more)) ++ " more stand" ++ (if List.length more == 1 then "s" else "") ++ " in line behind it.")
            }

        ( [], a :: more ) ->
            { head = clip 70 (cap a.title)
            , deck = if a.detail == "" then "Repairs have not yet been reported" else cap a.detail
            , open = a.open
            , first = sentence a.title ++ " " ++ sentence a.detail
                ++ (if a.since > 0 then " It has been so for " ++ span_ (d.now - a.since) ++ "." else "")
                ++ (if List.isEmpty more then "" else " " ++ cap (things (List.length more) "further fault") ++ " stand" ++ (if List.length more == 1 then "s" else "") ++ " on the books.")
            }

        ( [], [] ) ->
            if not (List.isEmpty slow) then
                { head = cap (things (List.length slow) "Flight") ++ " Long Overdue"
                , deck = "Oldest has been missed for " ++ span_ (d.now - oldest)
                , open = "need"
                , first = cap (things (List.length slow) "test flight") ++ (if List.length slow == 1 then " has" else " have") ++ " been in the air far longer than such flights take. The first was missed " ++ span_ (d.now - oldest) ++ " ago."
                }

            else if done >= 1 then
                { head = "Parity Reached", deck = "Every check on the list is closed", open = "prog", first = "The last of the checks has been closed." }

            else
                { head = "All Quiet on Every Front"
                , deck = "Nothing broken, nobody waiting; the work goes on"
                , open = "since"
                , first = "Nothing is broken and nothing waits for a decision. Readers may finish their coffee."
                }



-- THE PAGE


view : Paper -> Html msg
view d =
    let
        top =
            lead d

        working =
            List.filter (.state >> (==) "working") d.sessions

        busiest =
            d.sessions |> List.sortBy (.recent >> negate) |> List.head

        landedDay =
            List.sum (List.map (\( a, b ) -> a + b) d.hours)

        lost =
            List.sum (List.map Tuple.second d.hours)

        lastHour =
            d.hours |> List.reverse |> List.head |> Maybe.map (\( a, b ) -> a + b) |> Maybe.withDefault 0
    in
    div [ class "paper" ]
        [ div [ class "ears" ]
            [ div [ class "ear" ] [ b [] [ text "LATE EDITION" ], text ("Set at " ++ d.time ++ " and set again every five seconds") ]
            , h1 [] [ text "The OpenBC Courier" ]
            , div [ class "ear right" ] [ b [] [ text "WEATHER" ], text (weather d.cpu) ]
            ]
        , div [ class "date" ] [ span [] [ text ("No. " ++ (d.closed |> Maybe.map String.fromInt |> Maybe.withDefault "–")) ], span [] [ text d.date ], span [] [ text "All the news that is on record" ] ]
        , div [ class "front" ]
            [ article (class "lead" :: opens top.open)
                [ h2 [] [ text top.head ]
                , p [ class "deck" ] [ text top.deck ]
                , div [ class "body" ]
                    ([ p [ class "drop" ] [ text top.first ]
                     , p [] [ text (cap (count (List.length working)) ++ " of " ++ count (List.length d.sessions) ++ " sessions were at work when this page was set." ++ (busiest |> Maybe.map (\s -> " The busiest was " ++ s.name ++ (if s.says == "" then "." else ", which writes: “" ++ clip 170 s.says ++ "”")) |> Maybe.withDefault "")) ]
                     , p [] [ text (cap (things (List.length d.fly) "test flight") ++ " are in the air and " ++ count d.waiting ++ " wait" ++ (if d.waiting == 1 then "s" else "") ++ " on the ground. " ++ cap (count lastHour) ++ " came home in the last hour" ++ (if lost > 0 then "; of the day's " ++ thousands landedDay ++ ", " ++ count lost ++ " were lost." else ".")) ]
                     ]
                        ++ (case ( d.closed, d.checks ) of
                                ( Just c, Just n ) ->
                                    [ p [] [ text ("On the long road to parity with the original, " ++ String.fromInt c ++ " of " ++ String.fromInt n ++ " checks are now closed, which leaves " ++ String.fromInt (n - c) ++ " to go.") ] ]

                                _ ->
                                    []
                           )
                    )
                ]
            , aside []
                [ engraving d.hours landedDay
                , notices d
                ]
            ]
        , div [ class "rule" ] []
        , div [ class "below" ]
            [ part "letters" "From Our Correspondents" "What each session last wrote" (letters d)
            , part "ships" "Shipping News" "Flights in the air, by who sent them" (shipping d)
            , div [ class "mixed" ]
                [ part "race" "The Road to Parity" "Checks closed, stage by stage" (race d)
                , part "battle" "War Report" "The last battle, by the server's own count"
                    (if List.isEmpty d.war then
                        [ p [] [ text "No battle is on record." ] ]

                     else
                        List.map (\t -> p [] [ text t ]) (List.take 5 d.war)
                    )
                , part "unions" "Unions" "Lately joined to main" (List.take 5 d.merged |> List.map (\t -> p [] [ text t ]))
                ]
            ]
        , div [ class "small" ]
            [ part "wanted" "Wanted" "Who waits for what" (wanted d)
            , part "solved" "Put Right" "Troubles that are over" (List.take 6 d.solved |> List.map (\t -> p [] [ text (sentence (clip 110 t)) ]))
            ]
        ]


part : String -> String -> String -> List (Html msg) -> Html msg
part name title under body =
    if List.isEmpty body then
        text ""

    else
        section [ class name ] (h3 [] [ text title ] :: p [ class "under" ] [ text under ] :: body)


weather : Maybe Float -> String
weather cpu =
    case cpu of
        Nothing ->
            "No reading from this PC."

        Just c ->
            (if c < 25 then "Clear and calm" else if c < 60 then "Fresh, with a steady load" else if c < 85 then "Heavy load all round" else "Storm")
                ++ ". Processors at " ++ String.fromInt (round c) ++ " per cent."


notices : Paper -> Html msg
notices d =
    let
        slow =
            List.filter .slow d.alarms

        rest =
            List.filter (\a -> not a.slow || List.length slow < 2) d.alarms

        item a =
            li (opens a.open) [ b [] [ text (case a.kind of
                "you" -> "For you. "
                "broken" -> "Broken. "
                _ -> "Worth a look. ") ], text (sentence (clip 130 a.title)) ]

        slowly =
            if List.length slow > 1 then
                [ li (opens "need") [ b [] [ text "Broken. " ], text (cap (count (List.length slow)) ++ " flights run far too long.") ] ]

            else
                []

        all =
            slowly ++ List.map item (List.take 6 rest)
    in
    div [ class "notices" ]
        [ h3 [] [ text "Public Notices" ]
        , if List.isEmpty all then
            p [] [ text "None today." ]

          else
            ul [] all
        ]


letters : Paper -> List (Html msg)
letters d =
    d.sessions
        |> List.sortBy (\s -> ( if s.state == "working" then 0 else 1, negate s.recent ))
        |> List.map
            (\s ->
                p (opens s.key)
                    [ b [] [ text (String.toUpper s.name) ]
                    , text " — "
                    , text
                        (if s.says /= "" then
                            sentence (clip 190 s.says)

                         else if d.signed then
                            "No word."

                         else
                            cap s.state ++ "."
                        )
                    , i [] [ text (" (" ++ (if s.state == "working" then "" else s.state ++ ", ") ++ span_ (d.now - s.last) ++ " ago)") ]
                    ]
            )


shipping : Paper -> List (Html msg)
shipping d =
    let
        who =
            d.fly |> List.map .who |> List.sort |> List.foldr (\x l -> if List.head l == Just x then l else x :: l) []

        line j =
            div (class ("ship" ++ (if j.over then " late" else "")) :: opens ("fl:" ++ j.key))
                [ span [] [ text (j.scene ++ (if j.original then "" else " †")) ]
                , span [ class "dots" ] []
                , span [] [ text (let left = j.typical - j.elapsed in if j.over then "missing" else if left < 0 then "late" else "due in " ++ (if left < 90 then String.fromInt (round left) ++ " s" else String.fromInt (round (left / 60)) ++ " min")) ]
                ]
    in
    if List.isEmpty d.fly then
        [ p [] [ text "No sail in sight." ] ]

    else
        List.concatMap (\w -> h4 [] [ text w ] :: List.map line (List.filter (.who >> (==) w) d.fly)) who
            ++ [ p [ class "foot" ] [ text ("† on our own server; all others on the original. " ++ cap (count d.waiting) ++ " more in port.") ] ]


race : Paper -> List (Html msg)
race d =
    d.stages
        |> List.map
            (\m ->
                div (class "lane" :: opens "prog")
                    [ span [] [ text m.title ]
                    , b [] [ text (String.fromInt m.closed ++ " of " ++ String.fromInt m.checks) ]
                    , div [ class "track" ] [ i [ style "width" (String.fromFloat (100 * toFloat m.closed / toFloat (max 1 m.checks)) ++ "%") ] [] ]
                    ]
            )


wanted : Paper -> List (Html msg)
wanted d =
    d.sessions
        |> List.concatMap (\s -> s.waits |> List.map (\w -> ( s, w )))
        |> List.filter (\( _, w ) -> w.what /= "" && w.what /= "nothing")
        |> List.take 7
        |> List.map
            (\( s, w ) ->
                p (opens s.key)
                    [ b [] [ text (String.toUpper s.name) ]
                    , text " seeks "
                    , text (sentenceEnd (clip 120 w.what))
                    , text (if w.on == "owner" then " Apply to the owner." else if w.on == "" then "" else " Apply to " ++ w.on ++ ".")
                    ]
            )


sentenceEnd : String -> String
sentenceEnd s =
    if List.any (\e -> String.endsWith e s) [ ".", "?", "…" ] then s else s ++ "."


engraving : List ( Int, Int ) -> Int -> Html msg
engraving hours day =
    let
        most =
            hours |> List.map (\( a, b ) -> a + b) |> List.maximum |> Maybe.withDefault 1 |> max 1

        n v =
            toFloat v / toFloat most * 110

        f =
            String.fromFloat

        bar i ( good, bad ) =
            Svg.g []
                [ Svg.rect [ S.x (f (toFloat i * 13 + 2)), S.y (f (124 - n good)), S.width "10", S.height (f (n good)), S.fill "url(#hatch)", S.stroke "currentColor", S.strokeWidth ".8" ] []
                , Svg.rect [ S.x (f (toFloat i * 13 + 2)), S.y (f (124 - n good - n bad)), S.width "10", S.height (f (n bad)), S.fill "currentColor" ] []
                ]
    in
    if List.isEmpty hours then
        text ""

    else
        figure (opens "cap")
            [ Svg.svg [ S.viewBox "0 0 314 130" ]
                (Svg.defs [] [ Svg.pattern [ S.id "hatch", S.width "2.6", S.height "2.6", S.patternUnits "userSpaceOnUse", S.patternTransform "rotate(45)" ] [ Svg.line [ S.x1 "0", S.y1 "0", S.x2 "0", S.y2 "2.6", S.stroke "currentColor", S.strokeWidth "1.1" ] [] ] ]
                    :: Svg.line [ S.x1 "0", S.x2 "314", S.y1 "124.500", S.y2 "124.500", S.stroke "currentColor" ] []
                    :: List.indexedMap bar hours
                )
            , figcaption [] [ text (thousands day ++ " flights in a day and a night, hour by hour; the present hour is at the right. Solid black marks those that were lost.") ]
            ]
