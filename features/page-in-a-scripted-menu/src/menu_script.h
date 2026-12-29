// What is put behind two of the game's own menu scripts (Lua 5.1, plain text on the disc), so that they lead our panel. Nothing in here is the game's text. $CLASS, $ROW: filled in by src/gamemenu.cpp.
// The scripts speak with the port through functions that the game's scripts have anyway, with names of ours, all beginning with PC_:
//   App.GetUISetting: PC_ready, PC_rows, PC_count_N, PC_index_N (N: the row, from 0)       App.SetUISetting: PC_row_N (to this choice), PC_defaults       App.GetUIVariableString: PC_label_N, PC_help_N, PC_text_N_CHOICE
#pragma once
namespace menu_script {
inline const char* const kBoth = R"LUA(
do
   local C = $CLASS;
   local gameStart, gameEnd = C.Start, C.End;
   local function text( container, name, what )
      App.CastUITextComponent( container:GetComponent_UIComponent( name ) ):SetDynamicString( what );
   end

   function C:Start( )
      self.m_Recomp = nil;
      gameStart( self );
      if( App.GetUISetting( "PC_ready", 0 ) ~= 1 ) then return; end
      local panel = self.m_Layer:GetComponent_UIContainer( "RecompPanel" );
      self.m_RecompList = panel:GetComponent_UIContainer( "RecompList" );
      self.m_RecompRows = { };
      text( panel, "RecompTitle", "RECOMP SETTINGS" );
      text( panel, "RecompDefaultsText", "Reset to defaults" );
      for i = 0, App.GetUISetting( "PC_rows", 0 ) - 1 do
         local row = panel:GetComponent_UIContainer( "RecompRow" .. i );
         text( row, "Title", App.GetUIVariableString( "PC_label_" .. i ) );
         self.m_RecompRows[ i ] = { App.CastUIDynamicList( row:GetComponent_UIComponent( "List" ) ), -1, row };
      end
      App.AddEventHandler( "UI", "FormatComponent", "OnRecompFormat" );
      App.AddEventHandler( "UI", "FocusedDataIndexChanged", "OnRecompMoved" );
      App.AddEventHandler( "UI", "FocusChanged", "OnRecompFocus" );
      self.m_Recomp = panel;
      panel:SetFocused( FALSE );
      panel:SetVisible( FALSE );
      self:RecompRefresh( );
      self:RecompHelp( );
      self:RecompEnter( );
   end

   function C:End( )
      if( self.m_Recomp ~= nil ) then
         App.RemoveEventHandler( "UI", "FormatComponent", "OnRecompFormat" );
         App.RemoveEventHandler( "UI", "FocusedDataIndexChanged", "OnRecompMoved" );
         App.RemoveEventHandler( "UI", "FocusChanged", "OnRecompFocus" );
         self.m_Recomp = nil;
      end
      gameEnd( self );
   end

   -- The row of ours that a list belongs to, or nil
   function C:RecompRow( list )
      if( self.m_Recomp == nil or list == nil ) then return nil; end
      local owner = list:GetContainer( );
      if( owner == nil ) then return nil; end
      local found, last, n = string.find( owner:GetName( ), "^RecompRow(%d+)$" );
      if( found == nil ) then return nil; end
      return tonumber( n );
   end

   function C:RecompArrows( i )
      local row = self.m_RecompRows[ i ];
      local at, all = row[ 1 ]:GetAbsoluteIndex( ), row[ 2 ];
      local left, right = FALSE, FALSE;
      if( at > 0 ) then left = TRUE; end
      if( at < all - 1 ) then right = TRUE; end
      row[ 3 ]:GetComponent_UIComponent( "LeftArrow" ):SetVisible( left );
      row[ 3 ]:GetComponent_UIComponent( "RightArrow" ):SetVisible( right );
   end

   -- Brings every row to what is in force: at the start, and after a change by other means (F11, F2, a value that this PC refused)
   function C:RecompRefresh( )
      for i = 0, #self.m_RecompRows do
         local row = self.m_RecompRows[ i ];
         if( row ~= nil ) then
            local count = App.GetUISetting( "PC_count_" .. i, 0 );
            local index = App.GetUISetting( "PC_index_" .. i, 0 );
            local other = count ~= row[ 2 ];
            if( other ) then
               row[ 2 ] = count;
               row[ 1 ]:SetNumItems( count );
            end
            if( other or row[ 1 ]:GetAbsoluteIndex( ) ~= index ) then
               row[ 1 ]:SetSelectedAbsoluteIndex( index );
               row[ 1 ]:Repaint( );
               self:RecompArrows( i );
            end
         end
      end
   end

   function C:RecompHelp( )
      text( self.m_Recomp, "RecompHelp", App.GetUIVariableString( "PC_help_" .. self.m_RecompList:GetFocusedComponentIndex( ) ) );
   end

   function C:OnRecompFormat( args )
      local list = App.CastUIComponent( args:GetPointer( ) );
      local i = self:RecompRow( list );
      if( i ~= nil ) then
         local component = App.CastUIComponent( args:GetPointer( ) );
         local place = args:GetInt( );
         App.CastUITextComponent( component ):SetDynamicString( App.GetUIVariableString( "PC_text_" .. i .. "_" .. args:GetInt( ) ) );
      end
   end

   function C:OnRecompMoved( args )
      local i = self:RecompRow( App.CastUIComponent( args:GetPointer( ) ) );
      if( i ~= nil and self.m_Recomp:IsFocused( ) == TRUE ) then
         App.SetUISetting( "PC_row_" .. i, self.m_RecompRows[ i ][ 1 ]:GetAbsoluteIndex( ), 0 );
         self:RecompArrows( i );
      end
   end

   function C:OnRecompFocus( args )
      if( self.m_Recomp == nil ) then return; end
      local container = App.CastUIContainer( App.CastUIComponent( args:GetPointer( ) ) );
      if( App.IsSameUIComponent( self.m_RecompList, container ) == TRUE ) then self:RecompHelp( ); end
   end

   function C:OnRecompTick( )
      if( self.m_Recomp ~= nil and self.m_Recomp:IsVisible( ) == TRUE ) then self:RecompRefresh( ); end
   end

   function C:OnRecompDefaults( )
      if( self.m_Recomp == nil ) then return; end
      App.PlayUISound( "Accept" );
      App.SetUISetting( "PC_defaults", 1, 0 );
      self:RecompRefresh( );
   end

   -- Into the panel and out of it again
   function C:RecompOpen( )
      if( self.m_Recomp == nil ) then return; end
      App.PlayUISound( "Accept" );
      self.m_Recomp:SetVisible( TRUE );
      self.m_Recomp:SetFocused( TRUE );
      App.SetButtonLegend( "accept", FALSE, "STR_SELECT" );
      App.SetButtonLegend( "back", TRUE, "STR_BACK" );
   end
   function C:RecompLeave( list, back )
      if( self.m_Recomp == nil or self.m_Recomp:IsFocused( ) ~= TRUE ) then return false; end
      App.PlayUISound( "Back" );
      list:SetFocused( TRUE );
      App.SetButtonLegend( "accept", TRUE, "STR_SELECT" );
      App.SetButtonLegend( "back", back, "STR_BACK" );
      return true;
   end
end
)LUA";
// The Options of the main menu: a row of the game's list shows the panel beside it
inline const char* const kOptions = R"LUA(
do
   local C = OptionsFrontEnd;
   local gameFocus, gameBack = C.OnOptionsListFocusedChanged, C.OnBackKeypress;
   function C:RecompEnter( )
      App.CastUITextComponent( self.m_Layer:GetComponent_UIContainer( "RecompContainer" ):GetComponent_UIComponent( "RecompEntry" ) ):SetDynamicString( "Recomp Settings" );
      self:RecompShow( );
   end
   function C:RecompShow( )
      if( self.m_OptionsList:GetFocusedComponentIndex( ) == $ROW ) then
         App.SetButtonLegend( "accept", TRUE, "STR_SELECT" );
         self.m_Recomp:SetVisible( TRUE );
      else
         self.m_Recomp:SetVisible( FALSE );
      end
   end
   function C:OnOptionsListFocusedChanged( args )
      gameFocus( self, args );
      if( self.m_Recomp ~= nil and self.m_Recomp:IsFocused( ) ~= TRUE ) then self:RecompShow( ); end
   end
   function C:OnRecompKeypress( )
      self:RecompOpen( );
   end
   function C:OnBackKeypress( )
      if( not self:RecompLeave( self.m_Layer:GetComponent_UIContainer( "ColorContainer" ), TRUE ) ) then gameBack( self ); end
   end
end
)LUA";
// The pause menu: one more entry under Options, and none where the game leaves its Options out
inline const char* const kPause = R"LUA(
do
   local C = PauseMenu;
   local gameFormat, gameBack = C.OnFormatPauseList, C.OnBackKeypress;
   function C:RecompEnter( )
      local at = nil;
      for i = 1, #self.m_PauseListData do
         if( self.m_PauseListData[ i ][ 1 ] == "STR_OPTIONS" ) then at = i + 1; end
      end
      if( at == nil ) then return; end
      table.insert( self.m_PauseListData, at, { "RECOMP", self.RecompOpen, self.m_Recomp } );
      self.m_PauseList:SetNumItems( #self.m_PauseListData );
      self.m_PauseList:SetSelectedAbsoluteIndex( 0 );
      self.m_PauseList:Repaint( );
   end
   function C:OnFormatPauseList( args )
      local list = App.CastUIComponent( args:GetPointer( ) );
      if( App.IsSameUIComponent( list, self.m_PauseList ) == TRUE ) then
         local component = App.CastUIComponent( args:GetPointer( ) );
         local place = args:GetInt( );
         local entry = self.m_PauseListData[ args:GetInt( ) + 1 ];
         if( entry ~= nil and entry[ 1 ] == "RECOMP" ) then
            App.CastUITextComponent( App.CastUIContainer( component ):GetComponent_UIComponent( "Text" ) ):SetDynamicString( "RECOMP SETTINGS" );
            return;
         end
      end
      args:ResetArgs( );
      gameFormat( self, args );
   end
   function C:OnBackKeypress( )
      if( not self:RecompLeave( self.m_PauseRootList, FALSE ) ) then gameBack( self ); end
   end
end
)LUA";
}
